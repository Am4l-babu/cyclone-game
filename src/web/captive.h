/*
 * Captive portal routing decisions (pure logic, shared with the host tests).
 *
 * With every DNS name resolving to the device, an operating system's
 * connectivity check reaches us. Answering it with a redirect instead of the
 * response it expects is what marks the network as "sign-in required".
 */
#pragma once

#include "../core/cy_types.h"

namespace cy {

enum PortalAction : uint8_t {
  PORTAL_UI,         // serve the control panel
  PORTAL_API,        // handled by the API (never redirected)
  PORTAL_REDIRECT,   // 302 to the control panel
  PORTAL_NOT_FOUND,  // plain 404
};

/* The routes of the v1 firmware, still supported. */
bool isLegacyPath(const char *path);
uint8_t portalRoute(const char *hostHeader, const char *path, const char *apIp);

}  // namespace cy
