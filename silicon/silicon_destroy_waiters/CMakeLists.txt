ulmk_component_register(
    NAME         silicon_destroy_waiters
    ENABLED      OFF
    SOURCES
        src/root_thread.c
    REQUIRES     ulmk_userspace_drivers
    ROOT_THREAD
)
set_property(GLOBAL PROPERTY ULMK_DEVICES_silicon_destroy_waiters base)
