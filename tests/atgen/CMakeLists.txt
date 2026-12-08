project(atgen-tests C)

add_library(atgen-tests STATIC test_helper.c)
target_link_libraries(atgen-tests libGammu)

if(MYSQL_INCLUDE_DIR)
    include_directories(${MYSQL_INCLUDE_DIR})
endif()

if(POSTGRES_INCLUDE_DIR)
    include_directories(${POSTGRES_INCLUDE_DIR})
endif()

if(ODBC_INCLUDE_DIR)
    include_directories(${ODBC_INCLUDE_DIR})
endif()

MACRO(atgen_test TEST_NAME)
    add_executable(${TEST_NAME} ${TEST_NAME}.c)
    add_coverage(${TEST_NAME})
    target_link_libraries(${TEST_NAME} atgen-tests ${LIBINTL_LIBRARIES})
    add_test(${TEST_NAME} "${GAMMU_TEST_PATH}/atgen/${TEST_NAME}${CMAKE_EXECUTABLE_SUFFIX}")
ENDMACRO(atgen_test)

MACRO(smsd_test TEST_NAME)
    add_executable(${TEST_NAME} ${TEST_NAME}.c)
    add_coverage(${TEST_NAME})
    target_link_libraries(${TEST_NAME} atgen-tests gsmsd ${LIBINTL_LIBRARIES})
    add_test(${TEST_NAME} "${GAMMU_TEST_PATH}/atgen/${TEST_NAME}${CMAKE_EXECUTABLE_SUFFIX}")
ENDMACRO(smsd_test)

configure_file(smsd.cfg.in ${PROJECT_BINARY_DIR}/smsd.cfg)

add_custom_command(TARGET atgen-tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_BINARY_DIR}/inbox
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_BINARY_DIR}/outbox
        )

atgen_test(is-memory-enabled)
atgen_test(is-memory-writeable)
atgen_test(set-requested-sms-memory)
atgen_test(test-cpms-three-param)
atgen_test(set-date-time)
atgen_test(get-sim-imsi)

atgen_test(error-codes)
atgen_test(deferred-event)
atgen_test(incoming-sms-info)
atgen_test(incoming-sms)

atgen_test(gsm-set-cnmi-params)
atgen_test(test-reply-get-cnmi)
atgen_test(get-sms-location)
atgen_test(get-sms)
atgen_test(get-sms-text-fallback)
atgen_test(get-next-sms-locations)
atgen_test(get-sim-iccid)

if (HAVE_MYSQL_MYSQL_H OR LIBDBI_FOUND OR HAVE_POSTGRESQL_LIBPQ_FE_H OR ODBC_FOUND)
smsd_test(test_sql_time)
endif (HAVE_MYSQL_MYSQL_H OR LIBDBI_FOUND OR HAVE_POSTGRESQL_LIBPQ_FE_H OR ODBC_FOUND)

smsd_test(smsd-incoming-cds)
smsd_test(smsd-incoming-cmt)
smsd_test(smsd-incoming-cmti)
smsd_test(smsd-incoming-cmti-multipart)
smsd_test(smsd-poll-invalid-part)
smsd_test(smsd-processed-cache)
smsd_test(smsd-cancel-call)
smsd_test(smsd-incoming-ussd)
smsd_test(smsd-1-folder-getnextsms)

# A regression loops forever in GSM_LinkSMS, so fail it instead of hanging the run
set_tests_properties(smsd-poll-invalid-part PROPERTIES TIMEOUT 30)
