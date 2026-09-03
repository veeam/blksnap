/*
 * Copyright (C) 2022 Veeam Software Group GmbH <https://www.veeam.com/contacts.html>
 *
 * This file is part of libblksnap
 *
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU Lesser General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option) any
 * later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Lesser Public License for more
 * details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */
#include <atomic>

#include <blksnap/Tracker.h>
#include <blksnap/Snapshot.h>
#include <blksnap/Session.h>
#include <boost/filesystem.hpp>
#include <errno.h>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <linux/fiemap.h>
#include <linux/fs.h>
#include <list>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/types.h>
#include <thread>
#include <unistd.h>

namespace fs = boost::filesystem;

using namespace blksnap;

struct SState
{
    std::atomic<bool> stop;
    std::string diffStorage;
    std::mutex lock;
    std::list<std::string> errorMessage;
};

class CSession : public ISession
{
public:
    CSession(const std::vector<std::string>& devices,
             const std::string& diffStorageFilePath,
             const blksnap::SStorageRanges& storageRanges,
             const unsigned long long limit);
    ~CSession() override;

    bool GetError(std::string& errorMessage) override;

private:
    CSnapshotId m_id;

    std::shared_ptr<CSnapshot> m_ptrSnapshot;
    std::shared_ptr<SState> m_ptrState;
    std::shared_ptr<std::thread> m_ptrThread;
};

std::shared_ptr<ISession> ISession::Create(
    const std::vector<std::string>& devices,
    const std::string& diffStorageFilePath,
    const unsigned long long limit)
{
    blksnap::SStorageRanges storageRanges;
    return std::make_shared<CSession>(devices, diffStorageFilePath, storageRanges, limit);
}

std::shared_ptr<ISession> ISession::Create(
    const std::vector<std::string>& devices,
    const blksnap::SStorageRanges& storageRanges,
    const unsigned long long limit)
{
    std::string diffStorageFilePath;
    return std::make_shared<CSession>(devices, diffStorageFilePath, storageRanges, limit);
}

static void BlksnapThread(std::shared_ptr<CSnapshot> ptrCtl, std::shared_ptr<SState> ptrState)
{
    struct SBlksnapEvent ev;
    int diffStorageNumber = 1;
    bool is_eventReady;

    while (!ptrState->stop)
    {
        try
        {
            is_eventReady = ptrCtl->WaitEvent(100, ev);
        }
        catch (std::exception& ex)
        {
            std::cerr << ex.what() << std::endl;
            std::lock_guard<std::mutex> guard(ptrState->lock);
            ptrState->errorMessage.push_back(std::string(ex.what()));
            break;
        }

        if (!is_eventReady)
            continue;

        try
        {
            switch (ev.code)
            {
            case blksnap_event_code_corrupted:
                throw std::system_error(ev.corrupted.errorCode, std::generic_category(),
                    std::string("Snapshot corrupted for device " + std::to_string(ev.corrupted.origDevIdMj) + ":" + std::to_string(ev.corrupted.origDevIdMn)));
            case blksnap_event_code_no_space:
                {
                    const std::string msg = "The limit size of the difference storage has been reached";

                    std::cerr << msg << std::endl;
                    std::lock_guard<std::mutex> guard(ptrState->lock);
                    ptrState->errorMessage.push_back(std::string(msg));
                }
                break;
#ifdef BLKSNAP_MODIFICATION
            case blksnap_event_code_low_free_space:
                {
                    const std::string msg = "The request to increase the difference storage has been received";

                    std::cerr << msg << std::endl;
                    std::lock_guard<std::mutex> guard(ptrState->lock);
                    ptrState->errorMessage.push_back(std::string(msg));
                }
                break;
#endif
            default:
                throw std::runtime_error("Invalid blksnap event code received.");
            }
        }
        catch (std::exception& ex)
        {
            std::cerr << ex.what() << std::endl;
            std::lock_guard<std::mutex> guard(ptrState->lock);
            ptrState->errorMessage.push_back(std::string(ex.what()));
        }
    }
}

CSession::CSession(const std::vector<std::string>& devices, const std::string& diffStorageFilePath, const SStorageRanges& diffStorageRanges, const unsigned long long limit)
{
    for (const auto& name : devices)
        CTracker(name).Attach();

    // Create snapshot
    if (!diffStorageFilePath.empty())
        m_ptrSnapshot = CSnapshot::Create(diffStorageFilePath, limit);
    else if (!diffStorageRanges.ranges.empty()){
        m_ptrSnapshot = CSnapshot::Create(limit);

        std::vector<struct blksnap_sectors> sectors;
        for (const SRange& rg : diffStorageRanges.ranges)
        {
            struct blksnap_sectors sect = {
                .offset = rg.sector,
                .count = rg.count
            };
            sectors.push_back(sect);
        }

        m_ptrSnapshot->AppendStorage(diffStorageRanges.device, sectors.data(), sectors.size());
    }

    // Add devices to snapshot
    for (const auto& name : devices)
        CTracker(name).SnapshotAdd(m_ptrSnapshot->Id().Get());

    // Prepare state structure for thread
    m_ptrState = std::make_shared<SState>();
    m_ptrState->stop = false;

    // Append first portion for diff storage
    struct SBlksnapEvent ev;
    if (m_ptrSnapshot->WaitEvent(100, ev))
    {
        switch (ev.code)
        {
        case blksnap_event_code_corrupted:
            throw std::system_error(ev.corrupted.errorCode, std::generic_category(),
                                    std::string("Failed to create snapshot for device "
                                                + std::to_string(ev.corrupted.origDevIdMj) + ":"
                                                + std::to_string(ev.corrupted.origDevIdMn)));
        case blksnap_event_code_no_space:
            {
                const std::string noSpaceMsg = "The limit size of the difference storage has been reached";

                std::cerr << noSpaceMsg << std::endl;
                std::lock_guard<std::mutex> guard(m_ptrState->lock);
                m_ptrState->errorMessage.push_back(std::string(noSpaceMsg));
            }
            break;
#ifdef BLKSNAP_MODIFICATION
        case blksnap_event_code_low_free_space:
            {
                const std::string msg = "The request to increase the difference storage has been received";

                std::cerr << msg << std::endl;
                std::lock_guard<std::mutex> guard(m_ptrState->lock);
                m_ptrState->errorMessage.push_back(std::string(msg));
            }
            break;
#endif
        default:
            throw std::runtime_error("Invalid blksnap event code received.");
        }
    }

    // Start stretch snapshot thread
    m_ptrThread = std::make_shared<std::thread>(BlksnapThread, m_ptrSnapshot, m_ptrState);
    ::usleep(0);


    // Take snapshot
    m_ptrSnapshot->Take();
}

CSession::~CSession()
{
    // std::cout << "Destroy blksnap session" << std::endl;

    // Stop thread
    m_ptrState->stop = true;
    m_ptrThread->join();

    // Destroy snapshot
    try
    {
        m_ptrSnapshot->Destroy();
    }
    catch (std::exception& ex)
    {
        std::cerr << ex.what() << std::endl;
        return;
    }
}

bool CSession::GetError(std::string& errorMessage)
{
    std::lock_guard<std::mutex> guard(m_ptrState->lock);
    if (!m_ptrState->errorMessage.size())
        return false;

    errorMessage = m_ptrState->errorMessage.front();
    m_ptrState->errorMessage.pop_front();
    return true;
}
