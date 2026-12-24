#pragma once

// Rollback for wireless updates. After an update the new firmware is on trial:
// if the board restarts (crash, watchdog, power cycle) before the firmware has
// confirmed itself, the bootloader goes back to the previous one.
//
// It confirms itself once the main loop has been running for a while AND either the
// update page can be reached or the calculator has talked to it (unlocked), so a
// version that cannot be replaced wirelessly and cannot talk to the calculator is
// never kept. Firmware flashed over USB is not on trial.
//
// Include from exactly one .cpp file.

#include <Arduino.h>
#include "esp_ota_ops.h"

// Replaces the framework's default, which accepts new firmware at start-up.
extern "C" bool verifyRollbackLater() { return true; }

namespace Rollback {

constexpr unsigned long kConfirmAfterMs = 30000;

static bool onTrial = false;

inline bool isOnTrial() { return onTrial; }

inline void begin() {
    esp_ota_img_states_t state;
    onTrial = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
              state == ESP_OTA_IMG_PENDING_VERIFY;
    Serial.printf("Running from %s%s\n", esp_ota_get_running_partition()->label,
                  onTrial ? " (new firmware, not confirmed yet)" : "");
}

inline void poll(bool healthy) {
    if (!onTrial || !healthy || millis() < kConfirmAfterMs) return;
    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
        onTrial = false;
        Serial.println("New firmware confirmed");
    }
}

}  // namespace Rollback
