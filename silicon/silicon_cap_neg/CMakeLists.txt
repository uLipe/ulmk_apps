ulmk_component_register(
    NAME         silicon_cap_neg
    ENABLED      OFF
    SOURCES
        src/root_thread.c
    ROOT_THREAD
)

if(TARGET ulmk_comp_silicon_cap_neg AND "${ULMK_CONFIG_BOARD_RESOURCES}" STREQUAL "1")
    target_compile_definitions(ulmk_comp_silicon_cap_neg PRIVATE SILICON_BOOT_RESOURCES=1)
endif()
