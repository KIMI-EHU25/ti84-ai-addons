#pragma once

// Passwords kept out of git.
// Login for the wireless firmware update page (http://<board ip>:81/update).
// Copy this file to ota_secret.h (ignored by git) and set your own password.
#define OTA_USER "admin"
#define OTA_PASS "change-me"

// Passwords of the TI84 setup hotspot and the TI84CAM hotspot (8+ characters).
#define AP_PASS       "change-me"
#define DEBUG_AP_PASS "change-me"
