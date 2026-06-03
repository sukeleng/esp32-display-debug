# 主组件入口 — 源码指向 sample_project/main/
set(src_dir "${CMAKE_CURRENT_SOURCE_DIR}/../sample_project/main")

idf_component_register(
    SRCS "${src_dir}/app_menu.c"
         "${src_dir}/app_blood.c"
         "${src_dir}/app_gravity.c"
         "${src_dir}/app_quiz.c"
         "${src_dir}/app_bind.c"
         "${src_dir}/main.c"
    INCLUDE_DIRS "${src_dir}"
    PRIV_REQUIRES display bsp_hardware msa311 buttons max30102 esp_timer network nvs_flash
)
