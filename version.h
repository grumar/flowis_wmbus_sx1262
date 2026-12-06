// ---------------------------------------------------------------------------
//  Firmware version — the ONLY place to change it.
//
//  Semantic versioning (https://semver.org), one number for the whole fork
//  (both boards), the radio as build metadata after "+":
//
//    1.1.0+sx1276             release build (git tag v1.1.0, see CHANGELOG.md)
//    1.1.0+sx1276.g7e2587b    any other CI build: version of the last release
//                             line + the commit it was built from
//
//  MAJOR: config/MQTT topics or entities change incompatibly (re-setup needed)
//  MINOR: new features / entities, backwards compatible
//  PATCH: fixes only
//
//  Releasing: bump FW_VERSION_BASE + add the section to CHANGELOG.md on the
//  release branch, merge to master, tag vX.Y.Z — CI checks that all three
//  agree and publishes the binaries. Details: RELEASING.md.
// ---------------------------------------------------------------------------
#pragma once

#define FW_VERSION_BASE "1.1.0"

// Radio tag, lower case, from the board selection in wmbus_sx1262.h.
#if WMBUS_RADIO_SX1276
#define FW_RADIO_TAG "sx1276"
#else
#define FW_RADIO_TAG "sx1262"
#endif

// CI passes -DFW_BUILD_META=g<sha> (no quotes) for non-release builds.
#define FW_STR_(x) #x
#define FW_STR(x)  FW_STR_(x)
#ifdef FW_BUILD_META
#define FW_VERSION FW_VERSION_BASE "+" FW_RADIO_TAG "." FW_STR(FW_BUILD_META)
#else
#define FW_VERSION FW_VERSION_BASE "+" FW_RADIO_TAG
#endif
