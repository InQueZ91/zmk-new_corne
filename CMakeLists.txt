# This repo is loaded as a Zephyr module by ZMK's build workflow (zephyr/module.yml).
# Only the dongle enables CONFIG_CORNE_DONGLE_SCREEN; the halves compile nothing here.
if(CONFIG_CORNE_DONGLE_SCREEN)
  zephyr_library()
  # ZMK's own headers are private to the app target, so add them explicitly.
  zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
  zephyr_library_include_directories(include)
  zephyr_library_sources(
    src/dongle_screen/status_screen.c
    src/dongle_screen/halves.c
    src/dongle_screen/output.c
    src/dongle_screen/layer.c
    src/dongle_screen/cat.c
    src/dongle_screen/cat_frames.c
    src/dongle_screen/clock_weather.c
    src/dongle_screen/pc_data.c
    src/dongle_screen/pc_data_ble.c
    src/dongle_screen/reset_reason.c
    src/dongle_screen/rotate.c
    src/dongle_screen/icons.c
    src/dongle_screen/util.c
    src/dongle_screen/popup.c
    src/dongle_screen/state.c
    src/dongle_screen/pages.c
    src/dongle_screen/keys.c
    src/dongle_screen/connections.c
    src/dongle_screen/hold_keys.c
  )
endif()

if(CONFIG_CORNE_LAYER_HOLD_LOCK)
  zephyr_library_named(corne_behaviors)
  zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
  zephyr_library_include_directories(include)
  zephyr_library_sources(src/behaviors/layer_hold_lock.c)
endif()
