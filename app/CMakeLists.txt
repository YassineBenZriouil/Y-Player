if(WIN32)
  qt_add_executable(y-player WIN32 main.cpp BenchMode.cpp BenchMode.h y-player.rc)
elseif(APPLE)
  # Y-Player.app. The .icns (scripts/make_icon.py, Big Sur grid) is copied into Contents/Resources.
  set(_yp_icns "${CMAKE_CURRENT_SOURCE_DIR}/resources/y-player.icns")
  set_source_files_properties("${_yp_icns}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  qt_add_executable(y-player MACOSX_BUNDLE main.cpp BenchMode.cpp BenchMode.h "${_yp_icns}")
  set_target_properties(y-player PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    MACOSX_BUNDLE_ICON_FILE "y-player.icns"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.ybz.yplayer"
    MACOSX_BUNDLE_BUNDLE_NAME "Y-Player"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
else()
  qt_add_executable(y-player main.cpp BenchMode.cpp BenchMode.h)
endif()
# Window icon (main.cpp): the hicolor sizes for Windows/Linux title bars and taskbars, and the padded
# Big Sur tile for the macOS Dock (QApplication::setWindowIcon replaces the Dock icon at run time).
set(_yp_icon_sizes 16 24 32 48 64 128 256 512)
set(_yp_branding resources/y-player-macos.png)
foreach(_size IN LISTS _yp_icon_sizes)
  list(APPEND _yp_branding "resources/hicolor/${_size}x${_size}/apps/y-player.png")
endforeach()
qt_add_resources(y-player "branding" PREFIX "/icons" BASE resources FILES ${_yp_branding})

if(UNIX AND NOT APPLE)
  # Icon theme files for the desktop entry's Icon=y-player (platform/linux/FileAssociations.cpp).
  include(GNUInstallDirs)
  foreach(_size IN LISTS _yp_icon_sizes)
    install(FILES "resources/hicolor/${_size}x${_size}/apps/y-player.png"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${_size}x${_size}/apps")
  endforeach()
  install(FILES resources/hicolor/scalable/apps/y-player.svg
          DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
  # Binary and desktop entry for packaging (packaging/linux/make-appimage.sh, ADR-025). The entry's
  # file name is the kDesktopId that platform/linux/FileAssociations.cpp writes for "Open with".
  install(TARGETS y-player RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  install(FILES "${PROJECT_SOURCE_DIR}/packaging/linux/y-player.desktop"
          DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
endif()
set_target_properties(y-player PROPERTIES OUTPUT_NAME "Y-Player")
target_link_libraries(y-player PRIVATE yp_core yp_engine_mpv yp_platform yp_ui)
yp_target_defaults(y-player)

if(WIN32)
  # Make bin/ runnable in place: Qt DLLs + plugins next to the exe (libmpv is copied by Libmpv.cmake).
  get_target_property(_qmake Qt6::qmake IMPORTED_LOCATION)
  get_filename_component(_qt_bin "${_qmake}" DIRECTORY)
  add_custom_command(TARGET y-player POST_BUILD
    COMMAND "${_qt_bin}/windeployqt.exe" --no-translations --no-system-d3d-compiler --no-opengl-sw
            --no-compiler-runtime --verbose 0 "$<TARGET_FILE:y-player>"
    VERBATIM)
endif()
# macOS/Linux run in place against the system Qt and libmpv through the build rpath; bundling
# (macdeployqt, dylib rpaths, AppImage) is done by packaging/ (ADR-025).

# Translations (ADR-019): i18n/*.ts compiled to .qm and embedded at :/i18n. `cmake --build . --target
# update_translations` refreshes the .ts from the sources; i18n/fill_fr.py re-applies the French text.
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
qt_add_translations(TARGETS y-player
  SOURCE_TARGETS y-player yp_ui yp_core yp_engine_mpv yp_platform
  TS_FILES "${PROJECT_SOURCE_DIR}/i18n/yplayer_fr.ts"
  RESOURCE_PREFIX "/i18n"
  LUPDATE_OPTIONS -no-obsolete -locations relative)
