# The macOS build puts this in place of Xcode's clang and clang++, after lines
# that set `ccache`, `real`, `parts`, `root` and the CCACHE_ variables.
#
# Xcode can't build some objects of a target. On a machine that compiles one
# part of the Telegram target, the directory `parts` holds the number of the
# part, the number of parts and an empty object. What other machines compile
# becomes the empty object and never reaches the cache.
args=()
compile=
header=
previous=
object=
source=
dependencies=
diagnostics=
for arg; do
	case "$arg" in
	-c) compile=1 ;;
	*-header) header=1 ;;
	# -MMD would hide the headers of the SDK and the libraries from ccache.
	-MMD) arg=-MD ;;
	esac
	args+=("$arg")
	case "$previous" in
	-o) object="$arg" ;;
	-MF) dependencies="$arg" ;;
	-c) source="$arg" ;;
	--serialize-diagnostics) diagnostics="$arg" ;;
	esac
	previous="$arg"
done
compiler="$real${0##*/}"
if [ -z "$compile" ]; then
	exec "$compiler" "$@"
fi
if [ -n "$header" ]; then
	# Otherwise clang refuses a precompiled header from before this checkout.
	args+=(-Xclang -fno-pch-timestamp)
fi
# With only the language keys it uses, a file is not recompiled for the others.
subset="lang_subsets/${source#"$root"/Telegram/SourceFiles/}.h"
if [ -z "$header" ] && [ -f "$root/out/Telegram/gen/$subset" ]; then
	args+=("-DLANG_KEYS_SUBSET=\"$subset\"")
fi
if [ -z "$header" ] && [ -f "$parts/part" ]; then
	skip=
	case "$object" in
	*/td_*.build/Release/Objects-normal/*) skip=1 ;;
	*/Telegram.build/Release/Objects-normal/*)
		sum="$(cksum <<< "$source")"
		[ $((${sum%% *} % $(< "$parts/count") + 1)) = "$(< "$parts/part")" ] || skip=1
		;;
	esac
	if [ -n "$skip" ]; then
		cp "$parts/empty.o" "$object"
		[ -z "$diagnostics" ] || cp "$parts/empty.dia" "$diagnostics"
		[ -z "$dependencies" ] || echo "dependencies: $source" > "$dependencies"
		exit 0
	fi
fi
exec "$ccache" "$compiler" "${args[@]}"
