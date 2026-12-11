if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(gdox_dolphin_profile_tests tests/test_dolphin_profile.c
        src/app/dolphin_profile.c src/platform/user_storage_posix.c)
    target_include_directories(gdox_dolphin_profile_tests PRIVATE include src)
    target_link_libraries(gdox_dolphin_profile_tests PRIVATE gdox::services)
    gdox_enable_c_warnings(gdox_dolphin_profile_tests)
    add_test(NAME runtime.dolphin_profile COMMAND gdox_dolphin_profile_tests)
    gdox_label_tests(runtime runtime.dolphin_profile)
    add_executable(gdox_dolphin_process_tests tests/test_dolphin_process.c
        src/platform/dolphin_process_linux.c src/core/error.c)
    target_include_directories(gdox_dolphin_process_tests PRIVATE include src)
    target_link_options(gdox_dolphin_process_tests PRIVATE
        -Wl,--wrap=posix_spawn -Wl,--wrap=waitpid -Wl,--wrap=kill -Wl,--wrap=nanosleep)
    gdox_enable_c_warnings(gdox_dolphin_process_tests)
    add_test(NAME runtime.dolphin_process COMMAND gdox_dolphin_process_tests)
    gdox_label_tests(runtime runtime.dolphin_process)
endif()

add_executable(
    gdox_emulator_process_tests
    tests/test_emulator_process.c
)
target_link_libraries(gdox_emulator_process_tests PRIVATE gdox::platform)
target_include_directories(
    gdox_emulator_process_tests
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
)
gdox_enable_c_warnings(gdox_emulator_process_tests)
gdox_enable_test_crt(gdox_emulator_process_tests)
add_test(NAME runtime.emulator_process COMMAND gdox_emulator_process_tests)
gdox_label_tests(runtime runtime.emulator_process)

add_executable(
    gdox_xemu_process_stop_tests
    tests/test_xemu_process_stop.c
    src/app/xemu_process_stop.c
    src/core/error.c
)
target_include_directories(
    gdox_xemu_process_stop_tests
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
gdox_enable_c_warnings(gdox_xemu_process_stop_tests)
add_test(NAME runtime.xemu_process_stop COMMAND gdox_xemu_process_stop_tests)
gdox_label_tests(runtime runtime.xemu_process_stop)

add_executable(
    gdox_xenia_process_stop_tests
    tests/test_xenia_process_stop.c
    src/app/xenia_process_stop.c
    src/app/runtime_xenia.c
    src/core/error.c
)
target_include_directories(
    gdox_xenia_process_stop_tests
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
gdox_enable_c_warnings(gdox_xenia_process_stop_tests)
if(NOT WIN32)
    target_link_libraries(
        gdox_xenia_process_stop_tests
        PRIVATE Threads::Threads
    )
endif()
add_test(
    NAME runtime.xenia_process_stop
    COMMAND gdox_xenia_process_stop_tests
)
gdox_label_tests(runtime runtime.xenia_process_stop)

if(GDOX_BUILD_OPTICAL)
    add_executable(
        gdox_physical_media_monitor_tests
        tests/test_physical_media_monitor.c
        src/app/physical_media_monitor.c
    )
    target_include_directories(
        gdox_physical_media_monitor_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    gdox_enable_c_warnings(gdox_physical_media_monitor_tests)
    add_test(
        NAME runtime.physical_media_monitor
        COMMAND gdox_physical_media_monitor_tests
    )

    add_executable(
        gdox_runtime_physical_tests
        tests/test_runtime_physical.c
        src/app/runtime_physical.c
        src/app/physical_media_monitor.c
        src/app/optical_monitor.c
        src/core/error.c
    )
    target_include_directories(
        gdox_runtime_physical_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    gdox_enable_c_warnings(gdox_runtime_physical_tests)
    add_test(NAME runtime.physical COMMAND gdox_runtime_physical_tests)

    add_executable(
        gdox_runtime_actions_tests
        tests/test_runtime_actions.c
        src/app/runtime_actions.c
        src/app/optical_monitor.c
        src/app/runtime_commands.c
        src/core/error.c
    )
    target_include_directories(
        gdox_runtime_actions_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    gdox_enable_c_warnings(gdox_runtime_actions_tests)
    add_test(NAME runtime.actions COMMAND gdox_runtime_actions_tests)

    add_executable(
        gdox_runtime_playback_tests
        tests/test_runtime_playback.c
        src/app/runtime_playback.c
        src/app/runtime_state.c
        src/core/error.c
    )
    target_include_directories(
        gdox_runtime_playback_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    if(NOT WIN32)
        target_link_libraries(
            gdox_runtime_playback_tests
            PRIVATE Threads::Threads
        )
    endif()
    gdox_enable_c_warnings(gdox_runtime_playback_tests)
    add_test(NAME runtime.playback COMMAND gdox_runtime_playback_tests)

    add_executable(
        gdox_xenia_runtime_tests
        tests/test_xenia_runtime.c
    )
    target_include_directories(
        gdox_xenia_runtime_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_xenia_runtime_tests
        PRIVATE gdox::xenia
    )
    gdox_enable_c_warnings(gdox_xenia_runtime_tests)
    gdox_enable_test_crt(gdox_xenia_runtime_tests)
    add_test(NAME runtime.xenia COMMAND gdox_xenia_runtime_tests)

    gdox_label_tests(
        runtime
        runtime.physical_media_monitor
        runtime.physical
        runtime.actions
        runtime.playback
        runtime.xenia
    )

    add_executable(
        gdox_mt1887_profile_tests
        tests/test_mt1887_profile.c
    )
    target_include_directories(
        gdox_mt1887_profile_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(gdox_mt1887_profile_tests PRIVATE gdox::optical)
    gdox_enable_c_warnings(gdox_mt1887_profile_tests)
    add_test(
        NAME optical.mt1887_profile
        COMMAND gdox_mt1887_profile_tests
    )

    add_executable(
        gdox_mt1887_media_profile_tests
        tests/test_mt1887_media_profile.c
    )
    target_include_directories(
        gdox_mt1887_media_profile_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_mt1887_media_profile_tests
        PRIVATE gdox::optical
    )
    gdox_enable_c_warnings(gdox_mt1887_media_profile_tests)
    add_test(
        NAME optical.mt1887_media_profile
        COMMAND gdox_mt1887_media_profile_tests
    )

    add_executable(
        gdox_mt1887_source_tests
        tests/test_mt1887_source.c
    )
    target_include_directories(
        gdox_mt1887_source_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(gdox_mt1887_source_tests PRIVATE gdox::optical)
    gdox_enable_c_warnings(gdox_mt1887_source_tests)
    add_test(
        NAME optical.mt1887_source
        COMMAND gdox_mt1887_source_tests
    )

    add_executable(
        gdox_usb_bot_identity_tests
        tests/test_usb_bot_identity.c
    )
    target_include_directories(
        gdox_usb_bot_identity_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_usb_bot_identity_tests
        PRIVATE gdox::optical
    )
    gdox_enable_c_warnings(gdox_usb_bot_identity_tests)
    add_test(
        NAME optical.usb_bot_identity
        COMMAND gdox_usb_bot_identity_tests
    )

    add_executable(
        gdox_macos_device_selection_tests
        tests/test_usb_bot_macos_selection.c
        src/platform/usb_bot_macos.c
        src/platform/scsi_transport.c
        src/core/error.c
    )
    target_include_directories(gdox_macos_device_selection_tests PRIVATE include src)
    if(NOT WIN32)
        target_compile_definitions(gdox_macos_device_selection_tests PRIVATE _POSIX_C_SOURCE=200809L)
    endif()
    gdox_enable_c_warnings(gdox_macos_device_selection_tests)
    gdox_enable_test_crt(gdox_macos_device_selection_tests)
    add_test(NAME optical.macos_device_selection COMMAND gdox_macos_device_selection_tests)
    gdox_label_tests(optical optical.macos_device_selection)

    if(NOT APPLE AND NOT WIN32 AND TARGET PkgConfig::LIBUSB)
        add_executable(
            gdox_usb_bot_libusb_handoff_tests
            tests/test_usb_bot_libusb_handoff.c
        )
        target_include_directories(
            gdox_usb_bot_libusb_handoff_tests
            PRIVATE
                tests
                ${CMAKE_CURRENT_SOURCE_DIR}/src
        )
        target_link_libraries(
            gdox_usb_bot_libusb_handoff_tests
            PRIVATE gdox::optical PkgConfig::LIBUSB
        )
        gdox_enable_c_warnings(gdox_usb_bot_libusb_handoff_tests)
        add_test(
            NAME optical.usb_bot_libusb_handoff
            COMMAND gdox_usb_bot_libusb_handoff_tests
        )
        gdox_label_tests(optical optical.usb_bot_libusb_handoff)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_executable(
                gdox_linux_device_selection_tests
                tests/test_usb_bot_linux_selection.c
                src/platform/usb_bot_libusb.c
                src/platform/usb_bot_libusb_handoff.c
                src/platform/usb_bot_identity.c
                src/platform/scsi_transport.c
                src/core/error.c
            )
            target_include_directories(gdox_linux_device_selection_tests PRIVATE include src)
            target_link_libraries(gdox_linux_device_selection_tests PRIVATE PkgConfig::LIBUSB Threads::Threads)
            gdox_enable_c_warnings(gdox_linux_device_selection_tests)
            add_test(NAME optical.linux_device_selection COMMAND gdox_linux_device_selection_tests)
            gdox_label_tests(optical optical.linux_device_selection)
            add_executable(
                gdox_linux_optical_inventory_probe
                tests/linux_optical_inventory_probe.c
                src/platform/usb_bot_linux_devices.c
                src/platform/usb_bot_identity.c
                src/core/error.c
            )
            target_include_directories(gdox_linux_optical_inventory_probe PRIVATE include src)
            target_compile_definitions(gdox_linux_optical_inventory_probe PRIVATE GDOX_LINUX_DEVICES_TESTING=1)
            target_link_libraries(gdox_linux_optical_inventory_probe PRIVATE PkgConfig::LIBUSB)
            gdox_enable_c_warnings(gdox_linux_optical_inventory_probe)
            add_test(
                NAME optical.linux_device_inventory
                COMMAND ${Python3_EXECUTABLE}
                    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_linux_optical_inventory.py
                    --probe $<TARGET_FILE:gdox_linux_optical_inventory_probe>
                    --scratch-root ${CMAKE_CURRENT_BINARY_DIR}
            )
            gdox_label_tests(optical optical.linux_device_inventory)
        endif()
    endif()

    add_executable(gdox_gp08_tests tests/test_gp08_source.c)
    target_include_directories(
        gdox_gp08_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(gdox_gp08_tests PRIVATE gdox::optical)
    gdox_enable_c_warnings(gdox_gp08_tests)
    add_test(NAME optical.gp08 COMMAND gdox_gp08_tests)

    add_executable(
        gdox_asus_nr09_tests
        tests/test_asus_nr09_source.c
    )
    target_include_directories(
        gdox_asus_nr09_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_asus_nr09_tests
        PRIVATE gdox::optical
    )
    gdox_enable_c_warnings(gdox_asus_nr09_tests)
    add_test(
        NAME optical.asus_nr09
        COMMAND gdox_asus_nr09_tests
    )

    add_executable(
        gdox_mmc_commands_tests
        tests/test_mmc_commands.c
    )
    target_include_directories(
        gdox_mmc_commands_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_mmc_commands_tests
        PRIVATE gdox::optical
    )
    gdox_enable_c_warnings(gdox_mmc_commands_tests)
    add_test(
        NAME optical.mmc_commands
        COMMAND gdox_mmc_commands_tests
    )

    add_executable(
        gdox_optical_registry_tests
        tests/test_optical_registry.c
    )
    target_include_directories(
        gdox_optical_registry_tests
        PRIVATE
            tests
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_optical_registry_tests
        PRIVATE gdox::optical
    )
    gdox_enable_c_warnings(gdox_optical_registry_tests)
    add_test(
        NAME optical.registry
        COMMAND gdox_optical_registry_tests
    )

    gdox_label_tests(
        optical
        optical.mt1887_profile
        optical.mt1887_media_profile
        optical.mt1887_source
        optical.usb_bot_identity
        optical.gp08
        optical.asus_nr09
        optical.mmc_commands
        optical.registry
    )

    add_executable(
        gdox_runtime_request_tests
        tests/test_runtime_requests.c
    )
    target_include_directories(
        gdox_runtime_request_tests
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_runtime_request_tests
        PRIVATE gdox::runtime
    )
    gdox_enable_c_warnings(gdox_runtime_request_tests)
    add_test(
        NAME runtime.requests
        COMMAND gdox_runtime_request_tests
    )

    add_executable(
        gdox_runtime_shutdown_tests
        tests/test_runtime_shutdown.c
    )
    target_include_directories(
        gdox_runtime_shutdown_tests
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_runtime_shutdown_tests
        PRIVATE gdox::runtime
    )
    gdox_enable_c_warnings(gdox_runtime_shutdown_tests)
    add_test(
        NAME runtime.shutdown
        COMMAND gdox_runtime_shutdown_tests
    )

    add_executable(
        gdox_runtime_media_tests
        tests/test_runtime_media.c
    )
    target_include_directories(
        gdox_runtime_media_tests
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_runtime_media_tests
        PRIVATE gdox::runtime
    )
    gdox_enable_c_warnings(gdox_runtime_media_tests)
    gdox_enable_test_crt(gdox_runtime_media_tests)
    add_test(
        NAME runtime.media
        COMMAND gdox_runtime_media_tests
    )

    add_executable(
        gdox_drive_diagnostics_tests
        tests/test_drive_diagnostics.c
    )
    target_include_directories(
        gdox_drive_diagnostics_tests
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(
        gdox_drive_diagnostics_tests
        PRIVATE gdox::runtime
    )
    gdox_enable_c_warnings(gdox_drive_diagnostics_tests)
    add_test(
        NAME runtime.drive_diagnostics
        COMMAND gdox_drive_diagnostics_tests
    )

    gdox_label_tests(
        runtime
        runtime.requests
        runtime.shutdown
        runtime.media
        runtime.drive_diagnostics
    )

    if(NOT WIN32)
        add_executable(
            gdox_remote_scsi_transport_tests
            tests/test_remote_scsi_transport.c
            src/platform/remote_scsi_transport.c
            src/platform/scsi_transport.c
            src/core/error.c
        )
        target_include_directories(
            gdox_remote_scsi_transport_tests
            PRIVATE include src
        )
        target_link_libraries(
            gdox_remote_scsi_transport_tests
            PRIVATE Threads::Threads
        )
        gdox_enable_c_warnings(gdox_remote_scsi_transport_tests)
        add_test(
            NAME optical.remote_scsi_transport
            COMMAND gdox_remote_scsi_transport_tests
        )
        gdox_label_tests(optical optical.remote_scsi_transport)
    endif()
endif()

if(GDOX_BUILD_OPTICAL AND GDOX_BUILD_GAMECUBE)
    add_executable(gdox_runtime_gamecube_media_tests tests/test_runtime_gamecube_media.c)
    target_include_directories(gdox_runtime_gamecube_media_tests PRIVATE src)
    target_link_libraries(gdox_runtime_gamecube_media_tests PRIVATE gdox::runtime)
    target_link_options(gdox_runtime_gamecube_media_tests PRIVATE
        -Wl,--wrap=gdox_optical_open_device_media)
    gdox_enable_c_warnings(gdox_runtime_gamecube_media_tests)
    add_test(NAME runtime.gamecube_media COMMAND gdox_runtime_gamecube_media_tests)
    foreach(name gp63_gamecube_source gp63_sg_linux)
        add_executable(gdox_${name}_tests tests/test_${name}.c)
        target_include_directories(gdox_${name}_tests PRIVATE src tests)
        target_link_libraries(gdox_${name}_tests PRIVATE gdox::optical)
        gdox_enable_c_warnings(gdox_${name}_tests)
        add_test(NAME optical.${name} COMMAND gdox_${name}_tests)
    endforeach()
endif()

if(GDOX_BUILD_OPTICAL AND GDOX_BUILD_GAMECUBE)
    add_executable(gdox_gp63_gamecube_device_tests tests/test_gp63_gamecube_device.c
        src/platform/gp63_gamecube_device.c)
    target_include_directories(gdox_gp63_gamecube_device_tests PRIVATE src)
    target_link_libraries(gdox_gp63_gamecube_device_tests PRIVATE gdox::optical)
    gdox_enable_c_warnings(gdox_gp63_gamecube_device_tests)
    add_test(NAME optical.gp63_gamecube_device COMMAND gdox_gp63_gamecube_device_tests)
endif()
