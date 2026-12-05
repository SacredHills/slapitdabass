# Linux install layout and DEB / RPM packages.
install(DIRECTORY "${CMAKE_BINARY_DIR}/SlapItDaBass_artefacts/${CMAKE_BUILD_TYPE}/VST3/Slap It Da Bass.vst3"
        DESTINATION lib/vst3 USE_SOURCE_PERMISSIONS)
install(PROGRAMS "${CMAKE_BINARY_DIR}/SlapItDaBass_artefacts/${CMAKE_BUILD_TYPE}/Standalone/Slap It Da Bass"
        DESTINATION bin RENAME slapitdabass)
install(FILES Packaging/Linux/slapitdabass.desktop DESTINATION share/applications)
install(FILES Assets/Icons/icon.png DESTINATION share/icons/hicolor/512x512/apps RENAME slapitdabass.png)
install(FILES LICENSE README.md CHANGELOG.md THIRD_PARTY.md Documentation/UserManual.md Documentation/Installation.md
        DESTINATION share/doc/slapitdabass)

set(CPACK_PACKAGE_NAME slapitdabass)
set(CPACK_PACKAGE_VENDOR SacredHills)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_CONTACT "SacredHills <noreply@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Slap It Da Bass - multiband bass processor (VST3 and standalone)")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)

set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION sound)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# X11 libraries are loaded at run time by JUCE, so shlibdeps cannot see them.
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libx11-6, libxext6, libxrandr2, libxinerama1, libxcursor1")

set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "See LICENSE")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Multimedia")
set(CPACK_RPM_PACKAGE_REQUIRES "libX11, libXext, libXrandr, libXinerama, libXcursor")
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION /usr/lib /usr/lib/vst3 /usr/share/applications
    /usr/share/icons /usr/share/icons/hicolor /usr/share/icons/hicolor/512x512 /usr/share/icons/hicolor/512x512/apps)
include(CPack)
