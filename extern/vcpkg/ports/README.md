We prefer that cesium-native work with a stock release of vcpkg. 
However, if an overlay port is needed, it can be put in this directory.

## lmdb

LMDB 0.9.36, rather than the 0.9.35 in the pinned vcpkg, for its fix for large writes on Windows (ITS#10538). The static library is also built with hidden symbols, so that LMDB can't clash with another copy loaded into the same process when cesium-native is linked into a shared library such as a game engine plugin. Remove this port once the pinned vcpkg has 0.9.36 or later, if hiding the symbols is no longer needed.
