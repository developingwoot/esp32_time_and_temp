"""Inject the firmware version as a compile-time macro so the git tag is the single
source of truth.

Resolution order:
  1. FIRMWARE_VERSION env var  -> set by CI (.github/workflows/release.yml) from the tag.
  2. `git describe --tags`     -> local builds get a helpful version derived from git.
  3. "0.0.0-dev"               -> fallback when no git metadata is available.

A leading "v" is stripped so the value is a bare semver (e.g. v1.0.1 -> 1.0.1); the
device's compareSemver() parses "MAJOR.MINOR.PATCH" and any trailing suffix is ignored.
"""

import os
import subprocess

Import("env")  # noqa: F821 - provided by PlatformIO's SCons environment


def resolve_version():
    version = os.environ.get("FIRMWARE_VERSION")
    if not version:
        try:
            version = subprocess.check_output(
                ["git", "describe", "--tags", "--always", "--dirty"],
                stderr=subprocess.DEVNULL,
            ).decode().strip()
        except Exception:
            version = ""
    if not version:
        version = "0.0.0-dev"
    return version.lstrip("vV")


version = resolve_version()
print("Firmware version (injected): %s" % version)

# Produces -DFIRMWARE_VERSION=\"1.0.1\" so it is a string literal in C.
env.Append(CPPDEFINES=[("FIRMWARE_VERSION", '\\"%s\\"' % version)])  # noqa: F821
