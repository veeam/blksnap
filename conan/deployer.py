# Copyright (C) Veeam Software Group GmbH
#
# This file is a custom deployer for conan2 package manager.
# The purpose of this deployer is to copy content from 3rdparty dependencies into local build
# directory to make a full self-contained workspace with all necessary tools, libs and other resources.
#
# After successful execution it makes a directory structure like this:
# <output folder>
#     bin
#     include
#     lib
#
# Derived from VeeamAgentEx/Build/conan2/deployer.py in the veeamagentex repository, trimmed to
# what this build needs, so that both builds get the same layout from the same conan packages.


from conan.errors import ConanException
from conan.tools.files import copy
import shutil
import os


# List of symlinks to create in the output folder.
# For Linux libraries:
#   This is necessary because we cannot include symlinks in conan packages as far as they are downloaded on Windows too (for local builds for example).
symlinks = {
    'libblkid.so': 'libblkid.so.1',
    'libuuid.so': 'libuuid.so.1',
}


def deploy(graph, output_folder, **kwargs):
    # Clean the output folder before deploying new content.
    shutil.rmtree(output_folder, ignore_errors=True)

    # Copy required files from conan2 dependencies to the output folder.
    # We cannot just unpack conan2 packages to the output folder because
    # packages may contain different folder structure or extra files we don't need.
    for name, dep in graph.root.conanfile.dependencies.items():
        if dep.folders is None:
            raise ConanException(f"List of folders is not available for {name}.")

        dep_output_folder = output_folder

        # deploy bin folder
        copy(
            conanfile=graph.root.conanfile,
            pattern='*',
            src=f'{dep.folders.package_folder}/bin',
            dst=f'{dep_output_folder}/bin'
        )

        # deploy include folder
        copy(
            conanfile=graph.root.conanfile,
            pattern='*',
            src=f'{dep.folders.package_folder}/include',
            dst=f'{dep_output_folder}/include'
        )

        # deploy lib folder
        for pattern in ['*.a', '*.so*', '*.cmake']:
            copy(
                conanfile=graph.root.conanfile,
                pattern=pattern,
                src=f'{dep.folders.package_folder}/lib',
                dst=f'{dep_output_folder}/lib'
            )

    # Make required symlinks. See symlinks dictionary for details.
    for link, target in symlinks.items():
        link_path = os.path.join(output_folder, 'lib', link)
        if os.path.exists(os.path.join(output_folder, 'lib', target)) and not os.path.lexists(link_path):
            os.symlink(target, link_path)
