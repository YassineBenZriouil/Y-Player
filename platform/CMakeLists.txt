# yp_platform: OS integration behind platform-neutral headers (ADR-021). One target, one
# implementation directory per OS; callers include "platform/<Name>.h" only.
add_library(yp_platform STATIC
  FileAssociations.cpp FileAssociations.h
  SystemInfo.h
  WindowStyle.h)

if(WIN32)
  target_sources(yp_platform PRIVATE win/FileAssociations.cpp win/SystemInfo.cpp win/WindowStyle.cpp)
  target_link_libraries(yp_platform PUBLIC Qt6::Core PRIVATE dxgi shell32)
elseif(APPLE)
  target_sources(yp_platform PRIVATE mac/FileAssociations.mm mac/SystemInfo.mm mac/WindowStyle.mm)
  set_source_files_properties(mac/FileAssociations.mm mac/SystemInfo.mm mac/WindowStyle.mm
    PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_link_libraries(yp_platform PUBLIC Qt6::Core PRIVATE Qt6::Gui
    "-framework AppKit" "-framework CoreServices" "-framework Foundation" "-framework Metal"
    "-framework UniformTypeIdentifiers")
else()
  target_sources(yp_platform PRIVATE linux/FileAssociations.cpp linux/SystemInfo.cpp linux/WindowStyle.cpp)
  target_link_libraries(yp_platform PUBLIC Qt6::Core PRIVATE Qt6::Gui)
endif()
yp_target_defaults(yp_platform)
