# Sourced by the other scripts: where the repository is and where it builds.
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build=$(realpath -m "${RNRUNE_BUILD:-$root/build}")
