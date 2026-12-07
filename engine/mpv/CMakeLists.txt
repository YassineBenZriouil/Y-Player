add_library(yp_engine_mpv STATIC
  MpvEngine.cpp MpvEngine.h
  MpvInfo.cpp MpvInfo.h)
target_link_libraries(yp_engine_mpv PUBLIC yp_core PRIVATE Mpv::Mpv)
if(NOT WIN32)
  # macOS/Linux draw through mpv's OpenGL render API into a QOpenGLWidget (ADR-022). Windows keeps
  # the native-window path (ADR-003) and does not build or link any of this. GLOBAL: the static
  # library's link dependencies must also resolve where app/ and tests/ link it.
  find_package(Qt6 REQUIRED COMPONENTS OpenGL OpenGLWidgets GLOBAL)
  target_sources(yp_engine_mpv PRIVATE
    MpvGlWidget.cpp MpvGlWidget.h
    MpvRenderContext.cpp MpvRenderContext.h)
  target_link_libraries(yp_engine_mpv PRIVATE Qt6::OpenGL Qt6::OpenGLWidgets)
endif()
yp_target_defaults(yp_engine_mpv)
