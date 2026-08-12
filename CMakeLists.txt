# SPDX-License-Identifier: GPL-2.0+

cmake_minimum_required(VERSION 3.5)
project(blksnap)

set(CMAKE_CXX_STANDARD 14)

# Build dependencies (boost, libuuid) may come either from the system, as before, or from the
# conan packages shared with the VAL build. Run conan/get-conan-packages.sh to get them: it
# deploys a single self-contained prefix to deps/<target>, which is picked up here automatically.
# BLKSNAP_DEPS_DIR can also be set explicitly, e.g. when the build tree is not next to the prefix.
if(NOT DEFINED BLKSNAP_DEPS_DIR AND IS_DIRECTORY ${CMAKE_SOURCE_DIR}/deps/val-linux-x86_64)
    set(BLKSNAP_DEPS_DIR ${CMAKE_SOURCE_DIR}/deps/val-linux-x86_64)
endif()

if(BLKSNAP_DEPS_DIR)
    if(NOT IS_DIRECTORY ${BLKSNAP_DEPS_DIR})
        message(FATAL_ERROR "BLKSNAP_DEPS_DIR '${BLKSNAP_DEPS_DIR}' is not a directory. "
                            "Run conan/get-conan-packages.sh to deploy the dependencies.")
    endif()
    message(STATUS "Using dependencies from ${BLKSNAP_DEPS_DIR}")
    list(INSERT CMAKE_PREFIX_PATH 0 ${BLKSNAP_DEPS_DIR})
    # The conan boost package is a plain b2 'install --prefix' tree without BoostConfig.cmake,
    # so it has to be found by the FindBoost module and must not be mixed with a system boost.
    set(BOOST_ROOT ${BLKSNAP_DEPS_DIR})
    set(Boost_NO_BOOST_CMAKE ON)
    set(Boost_NO_SYSTEM_PATHS ON)
endif()

add_subdirectory(${CMAKE_SOURCE_DIR}/lib/blksnap)
add_subdirectory(${CMAKE_SOURCE_DIR}/tools/blksnap)
add_subdirectory(${CMAKE_SOURCE_DIR}/tests/cpp)

if(EXISTS ${CMAKE_SOURCE_DIR}/cmake/cmake_uninstall.cmake.in)
    configure_file(${CMAKE_SOURCE_DIR}/cmake/cmake_uninstall.cmake.in
                ${CMAKE_SOURCE_DIR}/cmake/cmake_uninstall.cmake @ONLY
    )
    add_custom_target(uninstall "${CMAKE_COMMAND}" -P "${CMAKE_SOURCE_DIR}/cmake/cmake_uninstall.cmake")
endif()