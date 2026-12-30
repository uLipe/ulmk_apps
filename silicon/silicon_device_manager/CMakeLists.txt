ulmk_component_register(
	NAME         silicon_device_manager
	ENABLED      OFF
	SOURCES
		src/root_thread.c
	REQUIRES
		ulmk_userspace_drivers
	ROOT_THREAD
)
set_property(GLOBAL PROPERTY ULMK_DEVICES_silicon_device_manager base)

# The custom display and pointer fixtures are not the PURE class protocols.
if(TARGET ulmk_comp_silicon_device_manager)
	target_include_directories(ulmk_comp_silicon_device_manager PRIVATE
		"${CMAKE_SOURCE_DIR}/tests/device_manager_common/include")
endif()
