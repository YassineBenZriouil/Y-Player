find_package(Qt6 REQUIRED COMPONENTS Test)

if(WIN32)
  get_target_property(_qmake Qt6::qmake IMPORTED_LOCATION)
  get_filename_component(_qt_prefix "${_qmake}/../.." ABSOLUTE)
endif()

function(yp_add_test name)
  qt_add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE Qt6::Test ${ARGN})
  yp_target_defaults(${name})
  add_test(NAME ${name} COMMAND ${name})
  if(WIN32)
    # Qt DLLs/plugins are only deployed next to the app; point tests at the Qt install instead.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION
      "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;QT_PLUGIN_PATH=set:${_qt_prefix}/plugins")
  else()
    # Qt and libmpv resolve through the build rpath. Tests never show a window: widgets go to
    # the offscreen platform plugin (QT_QPA_PLATFORM is overridden, not inherited).
    set_tests_properties(${name} PROPERTIES ENVIRONMENT_MODIFICATION "QT_QPA_PLATFORM=set:offscreen")
  endif()
endfunction()

yp_add_test(tst_logging yp_core)
yp_add_test(tst_playbackstate yp_core)
yp_add_test(tst_timeformat yp_core)
yp_add_test(tst_playlist yp_core)
yp_add_test(tst_playlistio yp_core)
yp_add_test(tst_library yp_core)
yp_add_test(tst_shortcutmap yp_ui)
yp_add_test(tst_mpvinfo yp_engine_mpv)
yp_add_test(tst_systeminfo yp_platform)

# Integration: real libmpv playback in a small native window (muted). Media lives in tests/media.
# Windows only for now; macOS/Linux skip until the render-API video path lands (TO_MAC.md, part B).
if(WIN32)
  yp_add_test(tst_mpvengine yp_engine_mpv Qt6::Widgets ole32)
else()
  yp_add_test(tst_mpvengine yp_engine_mpv Qt6::Widgets)
endif()
target_compile_definitions(tst_mpvengine PRIVATE YP_TEST_MEDIA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/media")
set_tests_properties(tst_mpvengine PROPERTIES TIMEOUT 600 LABELS integration)
