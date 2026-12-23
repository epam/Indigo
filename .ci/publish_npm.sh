#!/bin/bash
# Publishes indigo-ketcher to npm from a developer machine when the indigo-ci.yaml workflow cannot do it.
# Needs `npm login` and the package: the indigo-ketcher artifact of the workflow run, or a local build of the tag.
# Before a local build run `npm version <version of the tag>` in api/wasm/indigo-ketcher: the version in the sources
# has an extra suffix.
# Usage: .ci/publish_npm.sh dist/indigo-ketcher-<version>.tgz
set -euo pipefail

registry=https://registry.npmjs.org/

fail() {
    echo "$1" >&2
    exit 1
}

[[ $# -eq 1 ]] || fail "Usage: $0 <path to indigo-ketcher-<version>.tgz>"
[[ -f "$1" ]] || fail "Package file not found: $1"
package=$(realpath "$1")

identity=$(tar -xzOf "${package}" package/package.json |
    node -p 'const { name, version } = JSON.parse(require("fs").readFileSync(0)); name + "@" + version') ||
    fail "Not an npm package: $1"

[[ "${identity}" =~ ^indigo-ketcher@[0-9]+\.[0-9]+\.[0-9]+(-(dev|rc)\.[0-9]+)?$ ]] ||
    fail "Expected indigo-ketcher X.Y.Z, X.Y.Z-rc.N or X.Y.Z-dev.N, got ${identity}"
case "${BASH_REMATCH[2]}" in
    dev) tag=dev ;;
    rc) tag=beta ;;
    # Without an explicit tag npm refuses a patch of an older release line once a newer version is published.
    *) tag=latest ;;
esac

publish=(npm publish "${package}" --registry "${registry}" --tag "${tag}")

"${publish[@]}" --dry-run
account=$(npm whoami --registry "${registry}")
read -r -p "Publish ${identity} with the tag '${tag}' to ${registry} as ${account}? [y/N] " answer || true
[[ "${answer}" == [yY] ]] || fail "Not published"
"${publish[@]}"
