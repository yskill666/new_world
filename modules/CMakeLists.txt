target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/motor/dj_motor/dj_motor_ctrl.c
    ${CMAKE_CURRENT_LIST_DIR}/motor/dj_motor/dj_motor_drv.c
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/motor/dj_motor

)