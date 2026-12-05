idf_component_register(
    SRCS "Debug.c"        # 组件里的源文件
    INCLUDE_DIRS "."     # 头文件目录（当前目录即可）
    REQUIRES driver esp_timer INMP441           # 依赖的其他组件（如果没有就空着）
    
)
