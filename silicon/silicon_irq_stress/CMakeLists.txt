ulmk_component_register(
    NAME         silicon_irq_stress
    ENABLED      OFF
    SOURCES
        src/root_thread.c
    REQUIRES     ulmk_userspace_drivers
    ROOT_THREAD
)
if("${ULMK_ARCH}" STREQUAL "tricore")
    set_property(GLOBAL PROPERTY ULMK_DEVICES_silicon_irq_stress console)
endif()
