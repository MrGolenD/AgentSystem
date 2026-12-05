idf_component_register(
    SRCS "HHTTPS.c"
    INCLUDE_DIRS "."
    REQUIRES driver esp_http_client json nvs_flash esp_event mbedtls AI Debug esp_websocket_client BLE esp_netif lwip
    # 嵌入明道云服务器证书链(Let's Encrypt 新架构: ye2 -> ISRG Root YE -> ISRG Root X2 -> ISRG Root X1)
    # 内置 crt_bundle 缺少 ISRG Root YE, 无法验证该链, 故改用显式证书校验
    EMBED_TXTFILES "mingdao_ca.pem"
)
