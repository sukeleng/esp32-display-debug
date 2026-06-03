idf_component_register(
    SRCS "network.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_wifi esp_event nvs_flash esp_netif lwip
)