/* State of the &layer_lock key (src/behaviors/layer_hold_lock.c). */
#pragma once

#include <stdbool.h>

/* True while the key is held and the layer has not locked yet. */
bool layer_hold_lock_is_momentary(void);

/* Called when a held layer locks. Weak: the dongle screen implements it to redraw. */
void layer_hold_lock_changed(void);
