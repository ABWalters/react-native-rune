# Sourced by the other scripts: where the repository is and where it builds.
# A directory's full path, in the form the programs here read: on Windows D:/..., not Git's /d/...
case $(uname -s) in
  MINGW* | MSYS*) absolute() { (cd "$1" && pwd -W); } ;;
  *) absolute() { (cd "$1" && pwd); } ;;
esac
root=$(absolute "$(dirname "${BASH_SOURCE[0]}")/..")
mkdir -p "${RNRUNE_BUILD:-$root/build}"
build=$(absolute "${RNRUNE_BUILD:-$root/build}")
# The TLS library's assembly, built already: Windows then needs no NASM.
export AWS_LC_SYS_PREBUILT_NASM=1
# How a shared library's file name starts and ends.
case $(uname -s) in
  Darwin) dylib=dylib libprefix=lib ;;
  MINGW* | MSYS*) dylib=dll libprefix= ;;
  *) dylib=so libprefix=lib ;;
esac
