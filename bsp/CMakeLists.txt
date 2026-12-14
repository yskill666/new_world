target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/bsp_dwt/bsp_dwt.c
    ${CMAKE_CURRENT_LIST_DIR}/bsp_log/bsp_log.c
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/bsp_dwt
    ${CMAKE_CURRENT_LIST_DIR}/bsp_log
)