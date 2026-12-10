# kcenon-network-system portfile
# Zero-Asio C++20 asynchronous networking library (v1.0.0, KCENON_NETWORK_GENERATION == 2)
#
# Uses local project source when running as an overlay port from the project tree.
# The registry portfile (in kcenon/vcpkg-registry) downloads from GitHub tags.

get_filename_component(_port_parent "${CURRENT_PORT_DIR}" DIRECTORY)
get_filename_component(_project_root "${_port_parent}" DIRECTORY)

if(EXISTS "${_project_root}/CMakeLists.txt"
   AND EXISTS "${_project_root}/tools/check_standalone_headers.py")
    set(SOURCE_PATH "${_project_root}")
else()
    vcpkg_from_github(
        OUT_SOURCE_PATH SOURCE_PATH
        REPO kcenon/network_system
        REF "v${VERSION}"
        SHA512 0
        HEAD_REF main
    )
endif()

vcpkg_check_linkage(ONLY_STATIC_LIBRARY)

vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
    FEATURES
        tls KCENON_NETWORK_ENABLE_TLS
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        ${FEATURE_OPTIONS}
        -DKCENON_NETWORK_BUILD_TESTS=OFF
        -DKCENON_NETWORK_BUILD_EXAMPLES=OFF
        -DKCENON_NETWORK_STRICT_DEPS=ON
)

vcpkg_cmake_install()

vcpkg_cmake_config_fixup(
    PACKAGE_NAME network_system
    CONFIG_PATH lib/cmake/network_system
)

vcpkg_fixup_pkgconfig()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/share")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")

if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/usage")
    file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
endif()
