if(CONFIG_ZMK_BEHAVIOR_SENSOR_POSITION)
  target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/behavior_sensor_position.c)
endif()
target_sources_ifdef(CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/status_screen.c)
