ulmk_component_register(
    NAME         silicon_smp_ipc
    ENABLED      OFF
    SOURCES
        src/root_thread.c
    REQUIRES     ulmk_userspace_drivers
    ROOT_THREAD
)
set_property(GLOBAL PROPERTY ULMK_DEVICES_silicon_smp_ipc base)

if(TARGET ulmk_comp_silicon_smp_ipc AND NOT "${ULMK_CONFIG_ENABLE_SMP}" STREQUAL "1")
    message(FATAL_ERROR "silicon_smp_ipc requires --enable-smp")
endif()
