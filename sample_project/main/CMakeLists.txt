idf_component_register(SRCS "app_menu.c" "app_blood.c" "app_gravity.c" "app_quiz.c" "app_bind.c" "main.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES display bsp_hardware msa311 buttons max30102 esp_timer network nvs_flash)