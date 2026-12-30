ulmk_component_register(
    NAME         silicon_recv_or_notif_race
    ENABLED      OFF
    SOURCES
        src/root_thread.c
    REQUIRES     ulmk_userspace_drivers
    ROOT_THREAD
)
set_property(GLOBAL PROPERTY ULMK_DEVICES_silicon_recv_or_notif_race base)
