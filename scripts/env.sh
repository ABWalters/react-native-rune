# Sourced by the other scripts: where the repository is and where it builds.
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
mkdir -p "${RNRUNE_BUILD:-$root/build}"
build=$(cd "${RNRUNE_BUILD:-$root/build}" && pwd)
# What a shared library's file name ends in.
case $(uname -s) in
  Darwin) dylib=dylib ;;
  MINGW* | MSYS*) dylib=dll ;;
  *) dylib=so ;;
esac
