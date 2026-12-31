#!/bin/bash
# CMake runs the code generators through this. They are macOS programs here, so their Linux builds run instead.
program="$1"
shift
native="$CROSS_HOST_TOOLS/${program##*/}"
if [ -x "$native" ]; then
	exec "$native" "$@"
fi
exec "$program" "$@"
