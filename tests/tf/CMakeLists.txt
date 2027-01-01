# Tiberian Factions' tests (docs/testing.md): the mod's own compiled code, linked into programs of their own.
# -municode starts them at wmain, as the mod already has a main.
function(add_tf_program name)
    add_executable(${name} ${ARGN} $<TARGET_OBJECTS:RedAlert>)
    target_compile_definitions(${name} PRIVATE $<TARGET_PROPERTY:RedAlert,INTERFACE_COMPILE_DEFINITIONS>)
    target_include_directories(${name} PRIVATE $<TARGET_PROPERTY:RedAlert,INTERFACE_INCLUDE_DIRECTORIES>)
    target_link_libraries(${name} PRIVATE commonr ${STATIC_LIBS})
    target_link_options(${name} PRIVATE -municode)
    # The tests run on the build machine, whose files Wine keeps under Z:.
    if(CMAKE_HOST_UNIX)
        set(host_drive "Z:")
    endif()
    set(mod "${host_drive}${CMAKE_SOURCE_DIR}/resources/remaster_mods/Vanilla_RA")
    target_compile_definitions(${name} PRIVATE TF_TEST_MOD="${mod}" TF_TEST_RULES="${mod}/CCDATA/rules.ini"
        TF_TEST_MAPS="${host_drive}${CMAKE_SOURCE_DIR}/tests/tf/maps")
endfunction()

add_tf_program(tf_tests
    main.cpp
    campaigns.cpp
    grid.cpp
    houses.cpp
    missions.cpp
    music_codec.cpp
    news.cpp
    settings.cpp
    tables.cpp
    textures.cpp
    types.cpp
)
add_tf_program(tf_match match.cpp host.cpp clock.cpp)
add_tf_program(tf_mission mission.cpp host.cpp clock.cpp)
add_tf_program(tf_scenes main.cpp scenes.cpp host.cpp clock.cpp)
