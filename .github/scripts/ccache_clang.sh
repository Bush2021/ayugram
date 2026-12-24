# The macOS build puts this in place of Xcode's clang and clang++, after lines
# that set `ccache`, `real` and the CCACHE_ variables.
args=()
compile=
header=
for arg; do
	case "$arg" in
	-c) compile=1 ;;
	*-header) header=1 ;;
	# -MMD would hide the headers of the SDK and the libraries from ccache.
	-MMD) arg=-MD ;;
	esac
	args+=("$arg")
done
compiler="$real${0##*/}"
if [ -z "$compile" ]; then
	exec "$compiler" "$@"
fi
if [ -n "$header" ]; then
	# Otherwise clang refuses a precompiled header from before this checkout.
	args+=(-Xclang -fno-pch-timestamp)
fi
exec "$ccache" "$compiler" "${args[@]}"
