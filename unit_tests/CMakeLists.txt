include_directories(${Boost_INCLUDE_DIRS})

find_package(OpenSSL)

############################### VME ######################################
add_executable(vme_unit_tests
        vme_main.cpp
        CServerConfiguration_tests.cpp
        FixtureBase.cpp FixtureBase.h
        account_cpp_tests.cpp
        cNamelist_tests.cpp
        cintlist_tests.cpp
        color_type_tests.cpp
        combat_packet_tests.cpp
        comm_act_tests.cpp
        common_bonus_tests.cpp
        common_xp_tests.cpp
        eliza_tests.cpp
        files_tests.cpp
        fix_old_codes_tests.cpp
        html_attr_tests.cpp
        html_link_tests.cpp
        json_helper_tests.cpp
        old_texts_tests.cpp
        pc_data_tests.cpp
        pcsave_tests.cpp
        sessionlog_tests.cpp
        teach_tests.cpp
        textutil_tests.cpp
        unit_data_tests.cpp
        unit_fptr_tests.cpp
        unitwalk_tests.cpp
        weather_cpp_tests.cpp
        when_cache_tests.cpp
        when_limit_tests.cpp
        zone_type_tests.cpp
        )
target_link_options(vme_unit_tests PUBLIC -Wl,-zmuldefs)
target_compile_definitions(vme_unit_tests PUBLIC
        DMSERVER
        RAPIDJSON_HAS_STDSTRING
        )
target_link_libraries(vme_unit_tests
        vme_objs
        crypt
        ${Boost_LIBRARIES}
        pthread
        )
target_include_directories(vme_unit_tests PRIVATE ${CMAKE_SOURCE_DIR}/vme/src)
# Add the test for cmake
add_test(NAME vme_unit_tests
        COMMAND vme_unit_tests --log_level=all
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/vme/bin
        )

############################### VMC ######################################
add_executable(vmc_unit_tests
        vmc_main.cpp
        dilcheck_tests.cpp
        ChecksumDataset.cpp ChecksumDataset.h
        sha512.cpp sha512.h
        )
target_compile_definitions(vmc_unit_tests PUBLIC
        VMC_SRC
        VMC
        MUD_DEBUG
        RAPIDJSON_HAS_STDSTRING
        PROJECT_ROOT="${CMAKE_SOURCE_DIR}"
        )
target_include_directories(vmc_unit_tests PRIVATE ${CMAKE_SOURCE_DIR}/vme/src/vmc)
target_link_libraries(vmc_unit_tests
        vmc_objs
        pp_objs
        ${Boost_LIBRARIES}
        OpenSSL::Crypto
        )
# Add the test for cmake
add_test(NAME vmc_unit_tests
        COMMAND vmc_unit_tests --log_level=all
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/vme/bin
        )

# vmc refuses a zone in unit_tests/vmc_zones: -s is a syntax check (nothing written), and the test
# passes only on vmc's own message, not on any failure.
function(vmc_refuses name zone message)
    add_test(NAME vmc_refuses_${name}
            COMMAND ${CMAKE_SOURCE_DIR}/vme/bin/vmc -s -d ${CMAKE_SOURCE_DIR}/vme/etc/ -I${CMAKE_SOURCE_DIR}/vme/include/
                    ${CMAKE_SOURCE_DIR}/unit_tests/vmc_zones/${zone}
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/unit_tests/vmc_zones
            )
    set_tests_properties(vmc_refuses_${name} PROPERTIES PASS_REGULAR_EXPRESSION "${message}")
endfunction()

vmc_refuses(bad_door bad_door.zon "door direction index 12") # the reset stopped the server
vmc_refuses(division_by_zero div_zero.zon "division by zero") # vmc died of SIGFPE
vmc_refuses(remainder_by_zero mod_zero.zon "remainder by zero")
vmc_refuses(string_eq_operator string_comp.zon "\\$= is gone: use ==")
vmc_refuses(pointer_eq_operator ptr_eq.zon "#= is gone: use ==")
vmc_refuses(bad_equip_position bad_position.zon "equip position 300")

# "-I <dir>" with a space, as cc takes it: vmc took the directory for a zone ("Filename format error")
add_test(NAME vmc_include_dir_after_space
        COMMAND ${CMAKE_SOURCE_DIR}/vme/bin/vmc -s -q -d ${CMAKE_SOURCE_DIR}/vme/etc/ -I ${CMAKE_SOURCE_DIR}/vme/include/
                ${CMAKE_SOURCE_DIR}/unit_tests/vmc_zones/include_path.zon
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/unit_tests/vmc_zones
        )

# A tower shield and a huge crushing natural attack: the server takes them, vmc refused them
add_test(NAME vmc_tower_shield_and_huge_crush
        COMMAND ${CMAKE_SOURCE_DIR}/vme/bin/vmc -s -q -d ${CMAKE_SOURCE_DIR}/vme/etc/ -I${CMAKE_SOURCE_DIR}/vme/include/
                ${CMAKE_SOURCE_DIR}/unit_tests/vmc_zones/big_kinds.zon
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/unit_tests/vmc_zones
        )

############################### PP #######################################
add_executable(pp_unit_tests
        pp_main.cpp
        )
target_compile_definitions(pp_unit_tests PUBLIC
        DMSERVER
        RAPIDJSON_HAS_STDSTRING
        )
target_link_libraries(pp_unit_tests
        pp_objs
        ${Boost_LIBRARIES}
        )
# Add the test for cmake
add_test(NAME pp_unit_tests
        COMMAND pp_unit_tests --log_level=all
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/vme/bin
        )

############################### MPLEX ####################################
add_executable(mplex_unit_tests
        mplex_main.cpp
        ClientConnector_bounds_tests.cpp
        ClientConnector_tests.cpp
        MUDConnector_tests.cpp
        hook_tests.cpp
        )
target_compile_definitions(mplex_unit_tests PUBLIC
        DMSERVER
        RAPIDJSON_HAS_STDSTRING
        )
target_link_libraries(mplex_unit_tests
        mplex_objs
        crypt
        ${Boost_LIBRARIES}
        OpenSSL::SSL
        OpenSSL::Crypto
        pthread
        )
target_include_directories(mplex_unit_tests PRIVATE ${CMAKE_SOURCE_DIR}/vme/src ${CMAKE_SOURCE_DIR}/vme/src/mplex)
# Add the test for cmake
add_test(NAME mplex_unit_tests
        COMMAND mplex_unit_tests --log_level=all
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/vme/bin
        )

############################### DEFCOMP ##################################
add_executable(defcomp_unit_tests
        defcomp_main.cpp
        ChecksumDataset.cpp ChecksumDataset.h
        sha512.cpp sha512.h
        )
target_compile_definitions(defcomp_unit_tests PUBLIC
        DMSERVER
        RAPIDJSON_HAS_STDSTRING
        PROJECT_ROOT="${CMAKE_SOURCE_DIR}"
        )
target_link_libraries(defcomp_unit_tests
        defcomp_objs
        ${Boost_LIBRARIES}
        OpenSSL::Crypto
        )
# Add the test for cmake
add_test(NAME defcomp_unit_tests
        COMMAND defcomp_unit_tests --log_level=all
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/vme/bin
        )
