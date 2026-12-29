/**
 * Firebase Realtime Database PUT Example for ESP-IDF
 * This code establishes WiFi connection and sends data to 
 * Firebase Realtime Database via HTTP PUT requests with authentication
 */

 #include <string.h>
 #include "freertos/FreeRTOS.h"
 #include "freertos/task.h"
 #include "freertos/event_groups.h"
 #include "esp_system.h"
 #include "esp_wifi.h"
 #include "esp_event.h"
 #include "esp_log.h"
 #include "nvs_flash.h"
 #include "lwip/err.h"
 #include "lwip/sys.h"
 #include "esp_http_client.h"
 #include "cJSON.h"
 #include "esp_crt_bundle.h"
 #include "time.h"
 #include "esp_sntp.h"   
 
 // WiFi Configuration
 #define WIFI_SSID      "YOUR_WIFI_SSID"
 #define WIFI_PASS      "YOUR_WIFI_PASSWORD"
 #define WIFI_MAXIMUM_RETRY  5
 
 // Firebase Configuration
 #define FIREBASE_DATABASE_URL "[here your firebase database url]"
 #define FIREBASE_AUTH_SECRET "[here your firebase auth secret]"
 #define FIREBASE_PATH "/sensor_data" // Path where to store data in the database
 
 // FreeRTOS event group to signal WiFi connection status
 static EventGroupHandle_t s_wifi_event_group;
 
 // WiFi connection event bits
 #define WIFI_CONNECTED_BIT BIT0
 #define WIFI_FAIL_BIT      BIT1
 
 static const char *TAG = "FIREBASE_PUT";
 static int s_retry_num = 0;
 
 // WiFi event handler
 static void event_handler(void* arg, esp_event_base_t event_base,
                           int32_t event_id, void* event_data)
 {
     if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
         esp_wifi_connect();
     } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
         if (s_retry_num < WIFI_MAXIMUM_RETRY) {
             esp_wifi_connect();
             s_retry_num++;
             ESP_LOGI(TAG, "Retry to connect to the AP");
         } else {
             xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
         }
         ESP_LOGI(TAG, "Connect to the AP fail");
     } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
         ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
         ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
         s_retry_num = 0;
         xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
     }
 }
 
 // Initialize WiFi in station mode
 void wifi_init_sta(void)
 {
     s_wifi_event_group = xEventGroupCreate();
 
     ESP_ERROR_CHECK(esp_netif_init());
     ESP_ERROR_CHECK(esp_event_loop_create_default());
     esp_netif_create_default_wifi_sta();
 
     wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
     ESP_ERROR_CHECK(esp_wifi_init(&cfg));
 
     esp_event_handler_instance_t instance_any_id;
     esp_event_handler_instance_t instance_got_ip;
     ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                         ESP_EVENT_ANY_ID,
                                                         &event_handler,
                                                         NULL,
                                                         &instance_any_id));
     ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                         IP_EVENT_STA_GOT_IP,
                                                         &event_handler,
                                                         NULL,
                                                         &instance_got_ip));
 
     wifi_config_t wifi_config = {
         .sta = {
             .ssid = WIFI_SSID,
             .password = WIFI_PASS,
             .threshold.authmode = WIFI_AUTH_WPA2_PSK,
         },
     };
     ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
     ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
     ESP_ERROR_CHECK(esp_wifi_start());
 
     ESP_LOGI(TAG, "wifi_init_sta finished");
 
     // Wait for connection or failure
     EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
             WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
             pdFALSE,
             pdFALSE,
             portMAX_DELAY);
 
     if (bits & WIFI_CONNECTED_BIT) {
         ESP_LOGI(TAG, "connected to AP SSID:%s", WIFI_SSID);
     } else if (bits & WIFI_FAIL_BIT) {
         ESP_LOGI(TAG, "Failed to connect to SSID:%s", WIFI_SSID);
     } else {
         ESP_LOGE(TAG, "UNEXPECTED EVENT");
     }
 }
 
 // Initialize and synchronize time using SNTP
 void initialize_sntp(void) {
     ESP_LOGI(TAG, "Initializing SNTP");
     esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
     esp_sntp_setservername(0, "pool.ntp.org");
     esp_sntp_init();
 
     // Wait until time is set
     time_t now = 0;
     struct tm timeinfo = { 0 };
     int retry = 0;
     const int retry_count = 10;
     
     while (sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && ++retry < retry_count) {
         ESP_LOGI(TAG, "Waiting for system time to be set... (%d/%d)", retry, retry_count);
         vTaskDelay(2000 / portTICK_PERIOD_MS);
     }
     time(&now);
     localtime_r(&now, &timeinfo);
     
     ESP_LOGI(TAG, "Current time: %d-%02d-%02d %02d:%02d:%02d", 
              timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
              timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
 }
 
 // HTTP client event handler
 esp_err_t _http_event_handler(esp_http_client_event_t *evt)
 {
     static char *output_buffer;
     static int output_len;
     
     switch(evt->event_id) {
         case HTTP_EVENT_ERROR:
             ESP_LOGI(TAG, "HTTP_EVENT_ERROR");
             break;
         case HTTP_EVENT_ON_CONNECTED:
             ESP_LOGI(TAG, "HTTP_EVENT_ON_CONNECTED");
             break;
         case HTTP_EVENT_HEADER_SENT:
             ESP_LOGI(TAG, "HTTP_EVENT_HEADER_SENT");
             break;
         case HTTP_EVENT_ON_HEADER:
             ESP_LOGI(TAG, "HTTP_EVENT_ON_HEADER, key=%s, value=%s", evt->header_key, evt->header_value);
             break;
         case HTTP_EVENT_ON_DATA:
             ESP_LOGI(TAG, "HTTP_EVENT_ON_DATA, len=%d", evt->data_len);
             if (!esp_http_client_is_chunked_response(evt->client)) {
                 if (output_buffer == NULL) {
                     output_buffer = (char *)malloc(esp_http_client_get_content_length(evt->client) + 1);
                     output_len = 0;
                     if (output_buffer == NULL) {
                         ESP_LOGE(TAG, "Failed to allocate memory for output buffer");
                         return ESP_FAIL;
                     }
                 }
                 memcpy(output_buffer + output_len, evt->data, evt->data_len);
                 output_len += evt->data_len;
             }
             break;
         case HTTP_EVENT_ON_FINISH:
             ESP_LOGI(TAG, "HTTP_EVENT_ON_FINISH");
             if (output_buffer != NULL) {
                 output_buffer[output_len] = '\0';
                 ESP_LOGI(TAG, "Response: %s", output_buffer);
                 free(output_buffer);
                 output_buffer = NULL;
             }
             output_len = 0;
             break;
         case HTTP_EVENT_DISCONNECTED:
             ESP_LOGI(TAG, "HTTP_EVENT_DISCONNECTED");
             if (output_buffer != NULL) {
                 free(output_buffer);
                 output_buffer = NULL;
             }
             output_len = 0;
             break;
         default:
             break;
     }
     return ESP_OK;
 }
 
 // Create sensor data JSON
 char* create_sensor_data_json() {
     // Current time
     time_t now;
     time(&now);
     struct tm timeinfo;
     localtime_r(&now, &timeinfo);
     
     char timestamp[64];
     strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &timeinfo);
     
     // Create JSON object
     cJSON *root = cJSON_CreateObject();
     
     // Add sensor data fields
     cJSON_AddNumberToObject(root, "temperature", 23.5);
     cJSON_AddNumberToObject(root, "humidity", 55.2);
     cJSON_AddStringToObject(root, "status", "online");
     cJSON_AddStringToObject(root, "timestamp", timestamp);
     cJSON_AddNumberToObject(root, "unix_timestamp", (double)now);
     
     // Convert to string
     char *json_string = cJSON_Print(root);
     cJSON_Delete(root);
     
     return json_string;
 }
 
 // Send data to Firebase using PUT method with authentication
 esp_err_t put_data_to_firebase() {
     char *json_data = create_sensor_data_json();
     if (!json_data) {
         ESP_LOGE(TAG, "Failed to create JSON data");
         return ESP_FAIL;
     }
 
     ESP_LOGI(TAG, "Sending JSON data: %s", json_data);
 
     // Construct Firebase URL with authentication
     char url[384];
     snprintf(url, sizeof(url), "%s%s.json?auth=%s", 
              FIREBASE_DATABASE_URL, FIREBASE_PATH, FIREBASE_AUTH_SECRET);
     ESP_LOGI(TAG, "PUT URL: %s", url);
 
     // Configure HTTP client for PUT request
     esp_http_client_config_t config = {
         .url = url,
         .method = HTTP_METHOD_PUT,
         .event_handler = _http_event_handler,
         .crt_bundle_attach = esp_crt_bundle_attach,
         .timeout_ms = 10000,
         .skip_cert_common_name_check = true,
         .transport_type = HTTP_TRANSPORT_OVER_SSL,
         .buffer_size = 2048, // Increased buffer size
         .buffer_size_tx = 2048 // Increased transmission buffer size
     };
 
     esp_http_client_handle_t client = esp_http_client_init(&config);
     if (!client) {
         ESP_LOGE(TAG, "Failed to initialize HTTP client");
         free(json_data);
         return ESP_FAIL;
     }
 
     // Set content type header
     esp_http_client_set_header(client, "Content-Type", "application/json");
     
     // Set the JSON data as the PUT body
     esp_err_t err = esp_http_client_set_post_field(client, json_data, strlen(json_data));
     if (err != ESP_OK) {
         ESP_LOGE(TAG, "Failed to set POST field: %s", esp_err_to_name(err));
         esp_http_client_cleanup(client);
         free(json_data);
         return err;
     }
 
     // Perform the HTTP request
     err = esp_http_client_perform(client);
     if (err == ESP_OK) {
         int status_code = esp_http_client_get_status_code(client);
         ESP_LOGI(TAG, "HTTP PUT Status = %d", status_code);
         
         if (status_code >= 200 && status_code < 300) {
             ESP_LOGI(TAG, "Data successfully sent to Firebase");
         } else {
             ESP_LOGE(TAG, "Firebase returned error status: %d", status_code);
         }
     } else {
         ESP_LOGE(TAG, "HTTP PUT request failed: %s", esp_err_to_name(err));
     }
 
     // Clean up resources
     esp_http_client_cleanup(client);
     free(json_data);
     
     return err;
 }
 
 // Task to periodically send data to Firebase
 void firebase_put_task(void *pvParameters) {
     // Initial delay to ensure system is stable
     vTaskDelay(pdMS_TO_TICKS(5000));
     
     // Loop to periodically send data
     while (1) {
         ESP_LOGI(TAG, "Sending data to Firebase...");
         esp_err_t result = put_data_to_firebase();
         
         if (result == ESP_OK) {
             ESP_LOGI(TAG, "Data transmission completed");
         } else {
             ESP_LOGE(TAG, "Failed to send data to Firebase: %s", esp_err_to_name(result));
             
             // If we have connection issues, wait a bit before retrying
             vTaskDelay(pdMS_TO_TICKS(5000));
             continue;
         }
         
         // Wait 60 seconds before sending next data
         vTaskDelay(pdMS_TO_TICKS(60000));
     }
 }
 
 void app_main(void) {
     // Initialize NVS flash
     esp_err_t ret = nvs_flash_init();
     if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
         ESP_ERROR_CHECK(nvs_flash_erase());
         ret = nvs_flash_init();
     }
     ESP_ERROR_CHECK(ret);
 
     // Initialize and connect to WiFi
     ESP_LOGI(TAG, "Initializing WiFi");
     wifi_init_sta();
     
     // Initialize and synchronize time
     initialize_sntp();
     
     // Wait a bit to ensure system is fully initialized
     vTaskDelay(pdMS_TO_TICKS(2000));
     
     // Create task for Firebase operations with increased stack size
     xTaskCreate(firebase_put_task, "firebase_put_task", 8192, NULL, 5, NULL);
 }