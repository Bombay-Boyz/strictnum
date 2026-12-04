# In-tree overlay port: builds from the repository this file lives in, so CI
# verifies it against the checked-out commit. The registry port differs only
# in how SOURCE_PATH is obtained (vcpkg_from_github with a release tag and
# SHA512): see packaging/README.md.
set(VCPKG_BUILD_TYPE release) # header only: no debug variant

get_filename_component(SOURCE_PATH "${CURRENT_PORT_DIR}/../../../.." ABSOLUTE)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DSTRICTNUM_BUILD_TESTS=OFF
        -DSTRICTNUM_INSTALL=ON
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH share/cmake/strictnum PACKAGE_NAME strictnum)
vcpkg_fixup_pkgconfig()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
file(INSTALL "${CURRENT_PORT_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
