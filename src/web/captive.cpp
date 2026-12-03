#include "captive.h"

namespace cy {
namespace {

bool in(const char *path, const char *const *list, int n) {
  for (int i = 0; i < n; i++) {
    if (strEq(path, list[i])) return true;
  }
  return false;
}

/* Is the request addressed to the device itself? An absent Host counts. */
bool hostIsOurs(const char *host, const char *ip) {
  if (!host || !*host) return true;
  while (*ip) {
    if (*host++ != *ip++) return false;
  }
  return *host == 0 || strEq(host, ":80");
}

}  // namespace

bool isLegacyPath(const char *path) {
  static const char *const LEGACY[] = {"/speed",     "/bright",    "/preset",
                                       "/runcolor",  "/targcolor", "/addpreset",
                                       "/custompreset", "/delpreset"};
  return in(path, LEGACY, 8);
}

uint8_t portalRoute(const char *host, const char *path, const char *apIp) {
  /* Android, Apple, Windows and Firefox connectivity checks. */
  static const char *const PROBES[] = {
      "/generate_204",     "/gen_204",
      "/hotspot-detect.html", "/library/test/success.html",
      "/connecttest.txt",  "/ncsi.txt",
      "/redirect",         "/success.txt",
      "/canonical.html",   "/fwlink"};
  /* Redirecting these only causes repeated requests. */
  static const char *const IGNORED[] = {"/favicon.ico", "/wpad.dat"};

  if (strStarts(path, "/api/") || isLegacyPath(path)) return PORTAL_API;
  if (in(path, IGNORED, 2)) return PORTAL_NOT_FOUND;
  if (in(path, PROBES, 10) || !hostIsOurs(host, apIp)) return PORTAL_REDIRECT;
  if (strEq(path, "/") || strEq(path, "/index.html")) return PORTAL_UI;
  return PORTAL_REDIRECT;  // to "/", which is served above: no loop
}

}  // namespace cy
