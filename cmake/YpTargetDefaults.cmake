# Shared compile settings for every Y-Player target (ADR-020: MSVC on Windows, Clang/GCC elsewhere).

if(YP_CLANG_TIDY)
  find_program(YP_CLANG_TIDY_EXE NAMES clang-tidy
    HINTS "$ENV{ProgramFiles}/LLVM/bin" "C:/Program Files/LLVM/bin" /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin
    REQUIRED)
  message(STATUS "clang-tidy: ${YP_CLANG_TIDY_EXE}")
  # AUTOMOC output lives in the build tree; this config switches clang-tidy off for it.
  file(WRITE "${CMAKE_BINARY_DIR}/.clang-tidy" "Checks: '-*,misc-definitions-in-headers'\n")
endif()

function(yp_target_defaults target)
  target_compile_features(${target} PUBLIC cxx_std_20)
  target_include_directories(${target} PUBLIC "${PROJECT_SOURCE_DIR}")
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX /permissive- /utf-8 /Zc:__cplusplus)
    target_compile_definitions(${target} PRIVATE
      UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN QT_NO_KEYWORDS
      YP_VERSION="${PROJECT_VERSION}")
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      # GCC 13+ reports false positives for references into Qt temporaries (QList/QString accessors).
      target_compile_options(${target} PRIVATE -Wno-dangling-reference)
    endif()
    target_compile_definitions(${target} PRIVATE QT_NO_KEYWORDS YP_VERSION="${PROJECT_VERSION}")
  endif()
  if(YP_CLANG_TIDY)
    set(_tidy "${YP_CLANG_TIDY_EXE}")
    if(MSVC)
      # Newer MSVC STL headers hard-fail (STL1000) on a clang older than the one they were
      # released with; clang-tidy only parses, so allow the mismatch.
      list(APPEND _tidy "--extra-arg=/D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH")
    endif()
    set_target_properties(${target} PROPERTIES CXX_CLANG_TIDY "${_tidy}")
  endif()
endfunction()
