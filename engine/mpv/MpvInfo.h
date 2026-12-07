#pragma once

#include <QString>

namespace yp::mpv {

// Client API version of the loaded libmpv library (libmpv-2.dll on Windows, libmpv.2.dylib on
// macOS, libmpv.so.2 on Linux), e.g. "2.5".
QString loadedApiVersion();

// True when the loaded library's major API version matches the headers we compiled against.
bool loadedApiMatchesHeaders();

}  // namespace yp::mpv
