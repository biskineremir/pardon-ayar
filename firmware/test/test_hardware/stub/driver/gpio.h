#pragma once
constexpr int ESP_OK = 0, GPIO_NUM_3 = 3;
inline int gpio_pulldown_en(int) { return ESP_OK; }
inline int gpio_pulldown_dis(int) { return ESP_OK; }
