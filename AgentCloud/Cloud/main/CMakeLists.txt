idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    REQUIRES Wifi Uart Debug HHTTPS AI BLE Data INMP441
                  )
