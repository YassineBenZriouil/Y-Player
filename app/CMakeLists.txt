if(WIN32)
  qt_add_executable(y-player WIN32 main.cpp BenchMode.cpp BenchMode.h y-player.rc)
elseif(APPLE)
  qt_add_executable(y-player MACOSX_BUNDLE main.cpp BenchMode.cpp BenchMode.h)
  # Y-Player.app; the .icns is still to come (TO_MAC.md / context/ROADMAP.md).
  set_target_properties(y-player PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.ybz.yplayer"
    MACOSX_BUNDLE_BUNDLE_NAME "Y-Player"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
else()
  qt_add_executable(y-player main.cpp BenchMode.cpp BenchMode.h)
endif()
qt_add_resources(y-player "branding" PREFIX "/icons" BASE resources FILES resources/y-player.png)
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
# (macdeployqt, dylib rpaths, AppImage) belongs to release packaging.

# Translations (ADR-019): i18n/*.ts compiled to .qm and embedded at :/i18n. `cmake --build . --target
# update_translations` refreshes the .ts from the sources; i18n/fill_fr.py re-applies the French text.
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
qt_add_translations(TARGETS y-player
  SOURCE_TARGETS y-player yp_ui yp_core yp_engine_mpv yp_platform
  TS_FILES "${PROJECT_SOURCE_DIR}/i18n/yplayer_fr.ts"
  RESOURCE_PREFIX "/i18n"
  LUPDATE_OPTIONS -no-obsolete -locations relative)
