# Firebase Realtime Database — ESP-IDF HTTPS Example

A working **ESP32 / ESP-IDF** firmware example demonstrating how to connect an ESP32 to Wi-Fi, synchronize time via **SNTP**, serialize sensor telemetry as JSON using **`cJSON`**, and push records to **Firebase Realtime Database (RTDB)** over authenticated **HTTPS (`PUT`)** requests using `esp_http_client`.

---

## Features

- **Wi-Fi Station Mode (`esp_wifi`):** Automatic connection with retry handling via FreeRTOS Event Groups.
- **Secure HTTPS Client (`esp_http_client`):** Uses Espressif's built-in certificate bundle (`esp_crt_bundle`) for TLS verification with Firebase.
- **JSON Payload Builder (`cJSON`):** Formats structured sensor data ready for Firebase RTDB REST endpoints.
- **SNTP Time Sync (`esp_sntp`):** Synchronizes system time so telemetry records carry accurate timestamps.

---

## Tech Stack

- **Microcontroller:** ESP32 (ESP-IDF compatible targets)
- **Framework:** ESP-IDF (C / FreeRTOS)
- **Cloud Backend:** Firebase Realtime Database (REST API over HTTPS)
- **Libraries:** `esp_wifi`, `esp_http_client`, `esp_crt_bundle`, `cJSON`, `esp_sntp`, `nvs_flash`

---

## Project Structure

```text
firebase_esp_idf/
├── main/
│   ├── station_example_main.c   # Wi-Fi, SNTP, cJSON & Firebase HTTPS PUT logic
│   ├── Kconfig.projbuild        # Optional menuconfig Wi-Fi settings
│   └── CMakeLists.txt
├── CMakeLists.txt
└── sdkconfig.defaults
```

---

## Getting Started

1. **Install ESP-IDF**  
   Set up the toolchain using the [ESP-IDF Getting Started Guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/).

2. **Clone the repository**
   ```bash
   git clone https://github.com/aricagua/firebase_esp_idf.git
   cd firebase_esp_idf
   ```

3. **Configure Wi-Fi and Firebase credentials**  
   In `main/station_example_main.c`, replace the placeholders with your own values:
   ```c
   #define WIFI_SSID             "YOUR_WIFI_SSID"
   #define WIFI_PASS             "YOUR_WIFI_PASSWORD"
   #define FIREBASE_DATABASE_URL "https://<your-project>.firebaseio.com"
   #define FIREBASE_AUTH_SECRET  "<your-database-secret-or-token>"
   #define FIREBASE_PATH         "/sensor_data"
   ```

4. **Build, flash, and monitor**
   ```bash
   idf.py set-target esp32
   idf.py build
   idf.py -p <PORT> flash monitor
   ```

---

## Notes

- Keep real Wi-Fi passwords and Firebase secrets out of version control (use `menuconfig` / `sdkconfig` or untracked local headers in production).
