# The macOS 13 release on purpose. Later ones refer to symbols that the SDK of
# Xcode 14 does not have, while this one builds with every SDK since.
vcpkg_download_distfile(
    ARCHIVE
    URLS "https://developer.apple.com/metal/cpp/files/metal-cpp_${VERSION}.zip"
    FILENAME "metal-cpp_${VERSION}.zip"
    SHA512 d35133f2b8829a28129a1662f8bf0f81df9a7937cd943abc948329fcade35b5258892cdf8b134cec0d9828cb0db67a708922eab0c2f64a8367c9bbf0382e043e
)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}")

# Under a directory of its own: Foundation/ and Metal/ are also the names of the
# system frameworks. Consumers add include/metal-cpp to their include path.
file(INSTALL
    "${SOURCE_PATH}/Foundation"
    "${SOURCE_PATH}/Metal"
    "${SOURCE_PATH}/QuartzCore"
    DESTINATION "${CURRENT_PACKAGES_DIR}/include/metal-cpp"
    FILES_MATCHING PATTERN "*.hpp")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE.txt")
