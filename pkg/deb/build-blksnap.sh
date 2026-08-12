#!/bin/bash -e

if [ -n "$1" ]
then
	VERSION="$1"
else
	VERSION="1.0.0.0"
fi

CURR_DIR=$(pwd)
cd "../../"
ROOT_DIR=$(pwd)
BUILD_DIR=${ROOT_DIR}"/build/pkg"

# Build dependencies (boost, libuuid) are taken from the conan prefix deployed by
# conan/get-conan-packages.sh, if it is there, and from the system otherwise.
# The sources are built in ${BUILD_DIR}, so the prefix is passed on as an absolute path
# instead of being copied along with them.
if [ -z "${BLKSNAP_DEPS_DIR}" ] && [ -d "${ROOT_DIR}/deps/val-linux-x86_64" ]
then
	BLKSNAP_DEPS_DIR=${ROOT_DIR}"/deps/val-linux-x86_64"
fi
if [ -n "${BLKSNAP_DEPS_DIR}" ]
then
	BLKSNAP_DEPS_DIR=$(cd "${BLKSNAP_DEPS_DIR}" && pwd)
	echo "Using dependencies from ${BLKSNAP_DEPS_DIR}"
fi
export BLKSNAP_DEPS_DIR

# recreate build directory
rm -rf ${BUILD_DIR}
mkdir -p ${BUILD_DIR}

# copy sources to build directory
cp ${ROOT_DIR}"/CMakeLists.txt" ${BUILD_DIR}/
for SRC_DIR in include lib tests tools
do
	cp -r ${ROOT_DIR}"/"${SRC_DIR} ${BUILD_DIR}/
done

# prepare debian directory
cp -r ${CURR_DIR}/blksnap ${BUILD_DIR}/debian
cat > ${BUILD_DIR}/debian/changelog << EOF
blksnap (${VERSION}) stable; urgency=low

  * Release.
 -- Veeam Software Group GmbH <veeam_team@veeam.com>  $(date -R)
EOF

cd ${BUILD_DIR}

# build backage
dpkg-buildpackage -us -uc -b

cd ${CURR_DIR}
