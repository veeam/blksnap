#!/bin/bash -e

if [ -n "$1" ]
then
	VERSION="$1"
else
	VERSION="1.0.0.0"
fi

hash rpmbuild 2>/dev/null || { echo >&2 "The 'rpm-build' package is required."; exit 1; }
hash cmake 2>/dev/null || { echo >&2 "The 'cmake' package is required."; exit 1; }

CURR_DIR=$(pwd)
cd "../../../"
ROOT_DIR=$(pwd)

if [ -z "${BLKSNAP_DEPS_DIR}" ] && [ -d "${ROOT_DIR}/deps/val-linux-x86_64" ]
then
	BLKSNAP_DEPS_DIR=${ROOT_DIR}"/deps/val-linux-x86_64"
fi
if [ -n "${BLKSNAP_DEPS_DIR}" ]
then
	BLKSNAP_DEPS_DIR=$(cd "${BLKSNAP_DEPS_DIR}" && pwd)
	echo "Using dependencies from ${BLKSNAP_DEPS_DIR}"
	CMAKE_DEPS_FLAG="-DBLKSNAP_DEPS_DIR=${BLKSNAP_DEPS_DIR}"
fi

if [ -z "$(ls /usr/lib64/libcrypto.a /usr/lib/libcrypto.a 2>/dev/null | head -n 1)" ]
then
	CRYPTO_LIB=$(ls /usr/lib64/libcrypto.so /usr/lib/libcrypto.so 2>/dev/null | head -n 1)
	SSL_LIB=$(ls /usr/lib64/libssl.so /usr/lib/libssl.so 2>/dev/null | head -n 1)
	if [ -n "${CRYPTO_LIB}" ] && [ -n "${SSL_LIB}" ]
	then
		echo "Static OpenSSL is not available, using ${CRYPTO_LIB}"
		CMAKE_SSL_FLAGS="-DOPENSSL_CRYPTO_LIBRARY=${CRYPTO_LIB} -DOPENSSL_SSL_LIBRARY=${SSL_LIB}"
	fi
fi

BUILD_DIR=${ROOT_DIR}"/build/pkg"
rm -rf ${BUILD_DIR}/
mkdir -p ${BUILD_DIR}/

# copy spec
cp ${CURR_DIR}/blksnap.spec ${BUILD_DIR}/

# copy sources to build directory
SOURCE_DIR=${BUILD_DIR}/source
mkdir -p ${SOURCE_DIR}
cp ${ROOT_DIR}"/CMakeLists.txt" ${SOURCE_DIR}/
for SRC_DIR in cmake include lib tests tools
do
	cp -r ${ROOT_DIR}"/"${SRC_DIR} ${SOURCE_DIR}/
done

# build the tool, the library and the tests
cmake -S ${SOURCE_DIR} -B ${BUILD_DIR}/build	\
	-DCMAKE_INSTALL_PREFIX=/usr		\
	-DCMAKE_BUILD_TYPE=RelWithDebInfo	\
	${CMAKE_DEPS_FLAG} ${CMAKE_SSL_FLAGS}

cmake --build ${BUILD_DIR}/build -j${JOBS:-`nproc`}

# prepare content
CONTENT_DIR="${BUILD_DIR}/content"
mkdir -p ${CONTENT_DIR}
DESTDIR=${CONTENT_DIR} cmake --install ${BUILD_DIR}/build

# set package version
find ${BUILD_DIR} -maxdepth 1 -type f -exec sed -i 's/#PACKAGE_VERSION#/'${VERSION}'/g' {} +

cd ${BUILD_DIR}
HOME=${BUILD_DIR} fakeroot rpmbuild -bb --buildroot ${CONTENT_DIR} --nodeps blksnap.spec
find . -maxdepth 2 -name "*.rpm" -exec mv {} ../ \;

cd ${CURR_DIR}
