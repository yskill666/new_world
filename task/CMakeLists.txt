target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/RTT_task/RTT_task.c
)

# 2. 包含头文件路径（让外面能 include 到 RTT_task.h）
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/RTT_task
)