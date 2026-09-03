Name:           blksnap-tools
Version:        #PACKAGE_VERSION#
Release:        1
Summary:        Veeam Agent for Linux (blksnap utility)
Packager:       Veeam Software Group GmbH
Vendor:         Veeam Software Group GmbH
Group:          System Environment/Base
License:        GPL-2.0
URL:            http://github.com/veeam/blksnap
ExclusiveOS:    linux
Provides:       %{name} = %{version}

%description
Blksnap provides the ability to create non-persistent snapshots on
any block device and keep track of changed blocks.
It make possible do consistent backup without having to configure (or remake)
a system with restrictions in the filesystem choice or using LVM.

The blksnap tool allows to manage the module from the command line.
The program allows for execution of individual ioctls of the blksnap module.
The interface of the program may seem inconvenient to the user,
since it is assumed that it will be called by other applications.

This package contains the command line tool for use blksnap.

%package -n blksnap-devel
Summary:        Veeam Agent for Linux (blksnap development package)
Group:          Development/Libraries
Provides:       blksnap-dev = %{version}

%description -n blksnap-devel
Blksnap provides the ability to create non-persistent snapshots on
any block device and keep track of changed blocks.
It make possible do consistent backup without having to configure (or remake)
a system with restrictions in the filesystem choice or using LVM.

This package contains the static library and header files for blksnap.

%package -n blksnap-tests
Summary:        Veeam Agent for Linux (blksnap testing scripts)
Group:          Development/Tools
Requires:       bash
Requires:       blksnap-tools = %{version}

%description -n blksnap-tests
Blksnap provides the ability to create non-persistent snapshots on
any block device and keep track of changed blocks.
It make possible do consistent backup without having to configure (or remake)
a system with restrictions in the filesystem choice or using LVM.

The test scripts are written in bash and use the blksnap tool to control
the blksnap module. The test scripts allow to check the main functions of
the module. To implement complex test algorithms, C++ tests are implemented.

This package contains scripts for blksnap testing.

# Disable the building of the debug package(s).
%define debug_package %{nil}

%files
%defattr(644,root,root,755)
%attr(755,root,root) /usr/sbin/blksnap

%files -n blksnap-devel
%defattr(644,root,root,755)
/usr/include/blksnap
/usr/lib/libblksnap.a

%files -n blksnap-tests
%defattr(644,root,root,755)
%dir /opt/blksnap/tests
%attr(755,root,root) /opt/blksnap/tests/*.sh
%attr(755,root,root) /opt/blksnap/tests/test_*
%dir /opt/blksnap/tests/fio
%attr(755,root,root) /opt/blksnap/tests/fio/*.sh
/opt/blksnap/tests/fio/blksnap.fio

%clean
%{__rm} -rf %{buildroot}

#build definition
%define _rpmdir ./

%changelog
* Thu Sep 3 2026 Veeam Software GmbH veeam_team@veeam.com - #PACKAGE_VERSION#
- First release
