#pragma once

#include <Arduino.h>
#include <esp_ota_ops.h>
#include <memory>

class WebServer;

namespace lamp {

// Tüm işlemler aynı görevde çağrılır. PIN ve pil kontrolleri çağırana aittir.
class LampOta {
 public:
  LampOta();
  ~LampOta();
  String command(const String& cmd);
  bool write(const uint8_t* data, size_t length);
  void disconnected();
  void tick(bool powered);
  bool busy() const { return path_ != Path::Idle || ready_; }
  bool wifi() const { return server_ != nullptr; }
  size_t received() const { return received_; }
  size_t total() const { return total_; }
  bool reboot() const;
  String error() const { return error_; }

 private:
  enum class Path { Idle, Ble, Wifi };
  Path path_ = Path::Idle;
  std::unique_ptr<WebServer> server_;
  int dns_ = -1;
  String error_, ssid_, password_, session_;
  const esp_partition_t* target_ = nullptr;
  esp_ota_handle_t handle_ = 0;
  bool powered_ = false;
  bool writing_ = false, ready_ = false, requestOk_ = false;
  uint32_t lastWrite_ = 0, apStarted_ = 0, finished_ = 0;
  size_t received_ = 0, total_ = 0;
  uint8_t prefix_[288] = {};

  bool beginTransfer(Path path, size_t size);
  bool append(const uint8_t* data, size_t length);
  bool finish();
  bool fail(const char* reason);
  bool validPrefix() const;
  bool exactLength() const;
  bool expired() const;
  String openWifi();
  void closeWifi();
  void uploadChunk();
  void uploadReply();
};

}  // namespace lamp
