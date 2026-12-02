idf_component_register(
    SRCS "main.c" "../../tssi.c"
    INCLUDE_DIRS "../.."
    PRIV_REQUIRES driver esp_system esp_timer
)
