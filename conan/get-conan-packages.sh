#!/bin/bash
#
# Copyright (C) Veeam Software Group GmbH
#
# Downloads the 3rd-party build dependencies (boost, libuuid) as conan packages and deploys them
# into a single self-contained prefix: <repo root>/deps/<target>/{include,lib}.
#
# Usage: conan/get-conan-packages.sh [<target> ...]      (default target: val-linux-x86_64)
#
# The build picks the prefix up automatically (see BLKSNAP_DEPS_DIR in the top level CMakeLists.txt),
# so afterwards the usual 'cmake . && make' or 'pkg/deb/build-blksnap.sh <version>' needs no extra
# arguments. Without this prefix the build falls back to boost and libuuid from the system.
#
# Conan itself is not required on the host: it is installed into a repo-local virtual environment.
# The dependency list, the conan profile and the deployer are shared with the VAL build, see
# VeeamAgentEx/Build/conan2/ in the veeamagentex repository.

set -e

readonly WORKSPACE="$(cd "$(dirname "$0")/.." && pwd)"
readonly ARTIFACTORY_URL="https://artifactory.rd.veeam.dev/artifactory"
readonly PIP_REPO="${ARTIFACTORY_URL}/api/pypi/pip-group/simple"
readonly CONAN_REPO="${ARTIFACTORY_URL}/api/conan/conan-group"
readonly VEEAM_CONAN_VERSION="1.0.*"
readonly CONAN_REVISIONS_ENABLED="1"
readonly CONAN_HOME="${WORKSPACE}/.conan2"
readonly VENV_DIR="${WORKSPACE}/.venv"
readonly CONAN_CONFIG_DIR="${WORKSPACE}/conan"
export CONAN_REVISIONS_ENABLED CONAN_HOME

# Prefer the stdlib venv module (no host install needed); fall back to virtualenv on hosts
# that lack it (e.g. no python3-venv/ensurepip). Fail explicitly if neither is available.
if ! python3 -m venv "${VENV_DIR}"; then
    echo "python3 'venv' module unavailable, falling back to virtualenv..." >&2
    rm -rf "${VENV_DIR}"
    if ! python3 -m virtualenv "${VENV_DIR}"; then
        echo "ERROR: python3 has neither the 'venv' module nor 'virtualenv' available." >&2
        exit 1
    fi
fi
source "${VENV_DIR}/bin/activate"
python3 -m pip install --upgrade pip -i "${PIP_REPO}"
mkdir -p "${CONAN_HOME}"
python3 -m pip install "veeam-conan==${VEEAM_CONAN_VERSION}" -i "${PIP_REPO}"
conan remote disable "*"
conan remote add --force veeam "${CONAN_REPO}"
conan remote enable veeam
conan profile detect --force

TARGET_LIST="val-linux-x86_64"
if [ -n "$1" ]; then
    TARGET_LIST="$*"
fi
for target in ${TARGET_LIST}; do
    deps_file="${CONAN_CONFIG_DIR}/deps-${target}.txt"
    profile_file="${CONAN_CONFIG_DIR}/conan-profile-${target}.ini"
    output_folder="${WORKSPACE}/deps/${target}"
    rm -rf "${output_folder}"
    conan install "$deps_file" --profile="$profile_file" --remote=veeam --output-folder="$output_folder" --deployer="${CONAN_CONFIG_DIR}/deployer.py"
done
