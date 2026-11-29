"""Home Assistant entities used by M.A.R.S. 14 (menu 1 HUISSYSTEMEN, 1.4 AFSTANDSBEDIENING).
EXAMPLE with made-up entity ids.
The generator (tools/gen_demo.py) reads tools/ha_entiteiten.py when it exists, otherwise this example.
Copy ha_entiteiten_voorbeeld.py to ha_entiteiten.py and fill in your own entity ids (Settings > Entities).
M.A.R.S. only switches the four lights and the TV; the alarm can only be armed (via the script).
"""

E = {
    "licht_1": "switch.living_room_lights",
    "licht_2": "switch.extra_lights",
    "licht_3": "switch.garden_lights",
    "licht_4": "switch.hall_night_light",
    "kamer_temp": "sensor.thermostat_room_temperature",
    "kamer_doel": "sensor.thermostat_setpoint",
    "buiten_temp": "sensor.outdoor_temperature",
    "buiten_dauwpunt": "sensor.outdoor_dew_point",
    "kelder_temp": "sensor.basement_temperature",
    "kelder_rv": "sensor.basement_humidity",
    "vloer_aanvoer": "sensor.floor_heating_supply_temperature",
    "net_vermogen": "sensor.grid_power",
    "licht_vermogen": "sensor.lighting_power",
    "cv_aanvoer": "sensor.boiler_flow_temperature",
    "cv_modulatie": "sensor.boiler_modulation",
    "gas_vandaag": "sensor.gas_today",
    "branderstarts": "sensor.burner_starts_today",
    "kelder_dauwpunt": "sensor.basement_dew_point",
    "backup_storingen": "sensor.backup_problems",
    "takenlijst": "todo.chores",
    "updates": "sensor.updates_available",
    "alarm_gewapend": "input_boolean.alarm_armed",
    "alarm_script": "script.arm_alarm",
    "vloerpomp": "binary_sensor.floor_pump_running",
    "vakantie": "input_boolean.holiday_mode",
    "server_1": "binary_sensor.server_1_reachable",
    "server_2": "binary_sensor.server_2_reachable",
    "ha_bereikbaar": "binary_sensor.home_assistant_reachable",
    "veilig_0": "binary_sensor.alarm_base_station",
    "veilig_1": "binary_sensor.co_detector",
    "veilig_2": "binary_sensor.smoke_detector_1",
    "veilig_3": "binary_sensor.smoke_detector_2",
    "veilig_4": "binary_sensor.smoke_detector_3",
    "veilig_5": "input_boolean.water_leak",
    "kelder_richting": "sensor.basement_ventilation_mode",
    "backup_laatst": "sensor.backup_last_successful",
    "tv": "media_player.living_room_tv",
    "itv": "media_player.tv_box",
    "tv_remote": "remote.living_room_tv",
    "itv_remote": "remote.tv_box",
}
