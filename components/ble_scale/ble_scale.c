// components/ble_scale/ble_scale.c (Phiên bản Bluedroid)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ble_scale.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"

#define TAG "BLE_SCALE"

// Service & Char UUIDs (128-bit)
// Lưu ý: Bluedroid định nghĩa UUID mảng byte hơi ngược, nhưng ta dùng hàm set_raw để dễ hiểu
static uint8_t service_uuid[16] = {
    // 55550001-AA90-B39F-5A4B-E1B10100A03E (Little Endian for internal use if needed)
    0x3E, 0xA0, 0x00, 0x01, 0xB1, 0xE1, 0x4B, 0x5A, 0x9F, 0xB3, 0x90, 0xAA, 0x55, 0x55, 0x00, 0x01};

// Handle ID
static uint16_t char_meas_handle;
static uint16_t conn_id_save = 0xFFFF;
static bool is_connected = false;

// Callbacks
static ble_scale_cmd_cb_t s_cmd_cb = NULL;
static ble_scale_wifi_cb_t s_wifi_cb = NULL;

// Advertising Data (Cấu hình Legacy thuần túy để App Inventor dễ đọc)
static esp_ble_adv_data_t adv_data = {
    .set_scan_rsp = false,
    .include_name = true,
    .include_txpower = false,
    .min_interval = 0x0006,
    .max_interval = 0x0010,
    .appearance = 0x00,
    .manufacturer_len = 0,
    .p_manufacturer_data = NULL,
    .service_data_len = 0,
    .p_service_data = NULL,
    .service_uuid_len = 16,
    .p_service_uuid = service_uuid,
    .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
};

static esp_ble_adv_params_t adv_params = {
    .adv_int_min = 0x20, // Min 20ms
    .adv_int_max = 0x40, // Max 40ms
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC, // Cố gắng dùng Public
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

// --- GATTS CALLBACK (Xử lý Profile/Data) ---
static void gatts_event_handler(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t *param)
{
  switch (event)
  {
  case ESP_GATTS_REG_EVT:
    // Đăng ký Service sau khi App ID được register
    esp_ble_gap_set_device_name("SCAle"); // Tên ngắn < 8 ký tự
    esp_ble_gap_config_adv_data(&adv_data);

    // Tạo Service
    esp_gatt_srvc_id_t service_id;
    service_id.is_primary = true;
    service_id.id.inst_id = 0x00;
    service_id.id.uuid.len = ESP_UUID_LEN_128;
    memcpy(service_id.id.uuid.uuid.uuid128, service_uuid, 16);

    esp_ble_gatts_create_service(gatts_if, &service_id, 10); // 10 handles
    break;

  case ESP_GATTS_CREATE_EVT:
    // Thêm Characteristic Measurement
    esp_bt_uuid_t char_uuid;
    char_uuid.len = ESP_UUID_LEN_128;
    // UUID: ...0002
    memcpy(char_uuid.uuid.uuid128, service_uuid, 16);
    char_uuid.uuid.uuid128[12] = 0x02; // Sửa byte cuối (hoặc đầu tùy endian, test sau)

    esp_ble_gatts_add_char(param->create.service_handle, &char_uuid,
                           ESP_GATT_PERM_READ,
                           ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY,
                           NULL, NULL);

    // Start Service
    esp_ble_gatts_start_service(param->create.service_handle);
    break;

  case ESP_GATTS_ADD_CHAR_EVT:
    // Lưu lại Handle để Notify
    // Ở đây mình làm đơn giản, giả sử chỉ add 1 char trước để test connect
    char_meas_handle = param->add_char.attr_handle;

    // Thêm Descriptor (CCCD) để App đăng ký Notify được
    esp_bt_uuid_t descr_uuid;
    descr_uuid.len = ESP_UUID_LEN_16;
    descr_uuid.uuid.uuid16 = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;

    esp_ble_gatts_add_char_descr(param->add_char.service_handle, &descr_uuid,
                                 ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
                                 NULL, NULL);
    break;

  case ESP_GATTS_CONNECT_EVT:
    ESP_LOGI(TAG, "CONNECTED conn_id=%d", param->connect.conn_id);
    conn_id_save = param->connect.conn_id;
    is_connected = true;

    // Update connection params để tránh lỗi 133
    esp_ble_conn_update_params_t conn_params = {0};
    memcpy(conn_params.bda, param->connect.remote_bda, sizeof(esp_bd_addr_t));
    conn_params.latency = 0;
    conn_params.max_int = 0x20; // max_int = 32*1.25ms = 40ms
    conn_params.min_int = 0x10; // min_int = 16*1.25ms = 20ms
    conn_params.timeout = 400;  // timeout = 400*10ms = 4000ms
    esp_ble_gap_update_conn_params(&conn_params);
    break;

  case ESP_GATTS_DISCONNECT_EVT:
    ESP_LOGI(TAG, "DISCONNECTED");
    is_connected = false;
    esp_ble_gap_start_advertising(&adv_params);
    break;

  default:
    break;
  }
}

// --- GAP CALLBACK (Xử lý Quảng cáo) ---
static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param)
{
  switch (event)
  {
  case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
    esp_ble_gap_start_advertising(&adv_params);
    break;
  default:
    break;
  }
}

// --- API ---
esp_err_t ble_scale_start(const char *adv_name, ble_scale_cmd_cb_t cmd_cb, ble_scale_wifi_cb_t wifi_cb)
{
  s_cmd_cb = cmd_cb;
  s_wifi_cb = wifi_cb;

  // 1. Release Classic BT memory
  ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));

  // 2. Init Controller
  esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
  esp_bt_controller_init(&bt_cfg);
  esp_bt_controller_enable(ESP_BT_MODE_BLE);

  // 3. Init Bluedroid Host
  esp_bluedroid_init();
  esp_bluedroid_enable();

  // 4. Register Callbacks
  esp_ble_gatts_register_callback(gatts_event_handler);
  esp_ble_gap_register_callback(gap_event_handler);

  // 5. Register App Profile (App ID 0)
  esp_ble_gatts_app_register(0);

  return ESP_OK;
}

esp_err_t ble_scale_notify_measurement(const ble_scale_meas_t *m)
{
  if (!is_connected)
    return ESP_OK;

  char payload[64];
  int len = snprintf(payload, sizeof(payload),
                     "W:%.2f|Z:%.1f|S:%d",
                     m->weight_kg, m->impedance_ohm, (m->flags & 0x01));

  esp_ble_gatts_send_indicate(0, conn_id_save, char_meas_handle, len, (uint8_t *)payload, false);
  return ESP_OK;
}

// Các hàm dummy
esp_err_t ble_scale_update_battery(uint8_t p) { return ESP_OK; }
esp_err_t ble_scale_notify_status(uint8_t st) { return ESP_OK; }
void ble_scale_stop(void) {}