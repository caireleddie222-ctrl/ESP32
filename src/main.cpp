#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLE2902.h>

namespace {

// Replace these placeholders before uploading. Use build-time configuration or
// a secrets mechanism for a real deployment; do not commit real credentials.
constexpr char kWifiSsid[] = "ALHN-7A3C";
constexpr char kWifiPassword[] = "MEGAMIND";
constexpr char kWebsiteUrl[] = "http://192.168.1.11/IOT-Finals/index.php";

// ESP32 DevKit V1 / ESP32-WROOM-32 wiring used by the layout diagram.
// GPIO 6-11 are reserved for flash on classic ESP32 boards.
constexpr uint8_t kLeftEnable = 25;   // L298N ENA
constexpr uint8_t kLeftInput1 = 26;   // L298N IN1
constexpr uint8_t kLeftInput2 = 27;   // L298N IN2
constexpr uint8_t kRightEnable = 32;  // L298N ENB
constexpr uint8_t kRightInput1 = 33;  // L298N IN4
constexpr uint8_t kRightInput2 = 23;  // L298N IN3
constexpr uint8_t kEcho = 18;
constexpr uint8_t kTrigger = 17;
constexpr uint8_t kLeftMotorPwmChannel = 0;
constexpr uint8_t kRightMotorPwmChannel = 1;
constexpr uint32_t kMotorPwmFrequency = 1000;
constexpr uint8_t kMotorFullSpeed = 255;

constexpr uint32_t kStopDistanceCm = 35;
constexpr uint32_t kPingIntervalMs = 65;
constexpr uint32_t kEchoTimeoutUs = 25000;
constexpr uint32_t kCycleDelayMs = 2000;
constexpr uint32_t kHttpTimeoutMs = 10000;

enum class Motion { Stop, Forward, Backward, Left, Right };

uint32_t lastPingAt = 0;
bool obstacleAhead = false;

constexpr char kBluetoothName[] = "ESP32-RC-Car";
constexpr char kUartService[] = "6e400001-b5a3-f393-e0a9-e50e24dcca9e";
constexpr char kUartRx[] = "6e400002-b5a3-f393-e0a9-e50e24dcca9e";
constexpr char kUartTx[] = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

portMUX_TYPE bleLock = portMUX_INITIALIZER_UNLOCKED;
BLECharacteristic *txCharacteristic = nullptr;
bool bleConnected = false;
bool bleCommandPending = false;
Motion bleMotion = Motion::Stop;
char bleReceivedText[20] = {0};
bool bleNotifyPending = false;

const char *motionName(Motion motion) {
  switch (motion) {
    case Motion::Forward: return "Forward";
    case Motion::Backward: return "Backward";
    case Motion::Left: return "Left";
    case Motion::Right: return "Right";
    case Motion::Stop: return "Stop";
  }
  return "Unknown";
}

void configureMotor(uint8_t enable, uint8_t input1, uint8_t input2) {
  pinMode(input1, OUTPUT);
  pinMode(input2, OUTPUT);
  digitalWrite(input1, LOW);
  digitalWrite(input2, LOW);
  const uint8_t pwmChannel =
      enable == kLeftEnable ? kLeftMotorPwmChannel : kRightMotorPwmChannel;
  ledcSetup(pwmChannel, kMotorPwmFrequency, 8);
  ledcAttachPin(enable, pwmChannel);
  ledcWrite(pwmChannel, 0);
}

void setMotor(uint8_t enable, uint8_t input1, uint8_t input2,
              int direction) {
  // Positive firmware direction is the physical forward direction for this
  // wiring. IN1/IN2 and IN3/IN4 are reversed on the motors used here.
  digitalWrite(input1, direction < 0 ? HIGH : LOW);
  digitalWrite(input2, direction > 0 ? HIGH : LOW);
  const uint8_t pwmChannel =
      enable == kLeftEnable ? kLeftMotorPwmChannel : kRightMotorPwmChannel;
  ledcWrite(pwmChannel, direction == 0 ? 0 : kMotorFullSpeed);
}

void applyMotion(Motion motion) {
  switch (motion) {
    case Motion::Forward:
      setMotor(kLeftEnable, kLeftInput1, kLeftInput2, 1);
      setMotor(kRightEnable, kRightInput1, kRightInput2, 1);
      break;
    case Motion::Backward:
      setMotor(kLeftEnable, kLeftInput1, kLeftInput2, -1);
      setMotor(kRightEnable, kRightInput1, kRightInput2, -1);
      break;
    case Motion::Left:
      setMotor(kLeftEnable, kLeftInput1, kLeftInput2, -1);
      setMotor(kRightEnable, kRightInput1, kRightInput2, 1);
      break;
    case Motion::Right:
      setMotor(kLeftEnable, kLeftInput1, kLeftInput2, 1);
      setMotor(kRightEnable, kRightInput1, kRightInput2, -1);
      break;
    case Motion::Stop:
      setMotor(kLeftEnable, kLeftInput1, kLeftInput2, 0);
      setMotor(kRightEnable, kRightInput1, kRightInput2, 0);
      break;
  }
}

void updateObstacleReading() {
  const uint32_t now = millis();
  if (now - lastPingAt < kPingIntervalMs) {
    return;
  }
  lastPingAt = now;

  digitalWrite(kTrigger, LOW);
  delayMicroseconds(2);
  digitalWrite(kTrigger, HIGH);
  delayMicroseconds(10);
  digitalWrite(kTrigger, LOW);

  const uint32_t echoUs = pulseIn(kEcho, HIGH, kEchoTimeoutUs);
  obstacleAhead = echoUs > 0 && echoUs <= kStopDistanceCm * 58;
}

String appendCommandParameter(const char *command) {
  String url(kWebsiteUrl);
  const char separator = url.indexOf('?') >= 0 ? '&' : '?';
  url += separator;
  url += "command=";
  url += command;
  return url;
}

void pingWebsite(const char *command) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("HTTP: NOT SENT - Wi-Fi is disconnected");
    return;
  }

  const String url = appendCommandParameter(command);
  Serial.print("Command sent: ");
  Serial.println(command);
  Serial.print("HTTP request URL: ");
  Serial.println(url);

  HTTPClient http;
  http.setTimeout(kHttpTimeoutMs);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(url)) {
    Serial.println("HTTP: FAILED to initialize connection");
    return;
  }

  http.setUserAgent("ESP32-WiFi-Motion-Test");
  const int httpStatus = http.GET();
  if (httpStatus > 0) {
    Serial.printf("HTTP status: %d %s\n",
                  httpStatus, http.errorToString(httpStatus).c_str());
    String response = http.getString();
    response.replace('\n', ' ');
    if (response.length() > 512) {
      response.remove(512);
      response += "...";
    }
    Serial.print("Website response: ");
    Serial.println(response);
  } else {
    Serial.printf("HTTP connection failed: %d %s\n",
                  httpStatus, http.errorToString(httpStatus).c_str());
  }
  http.end();
}

void websiteReportTask(void *parameter) {
  char *command = static_cast<char *>(parameter);
  pingWebsite(command);
  vPortFree(command);
  vTaskDelete(nullptr);
}

void reportWebsiteCommand(const char *command) {
  const size_t length = strlen(command) + 1;
  char *parameter = static_cast<char *>(pvPortMalloc(length));
  if (parameter == nullptr) {
    Serial.println("HTTP: unable to allocate reporting task parameter");
    return;
  }
  memcpy(parameter, command, length);
  if (xTaskCreatePinnedToCore(
          websiteReportTask, "website-report", 8192, parameter, 1, nullptr, 0) != pdPASS) {
    vPortFree(parameter);
    Serial.println("HTTP: unable to start reporting task");
  }
}

void runCommand(const char *name, Motion motion) {
  if (motion != Motion::Stop && motion != Motion::Backward && obstacleAhead) {
    Serial.println("Obstacle stop active: motor command suppressed");
  } else {
    applyMotion(motion);
  }

  pingWebsite(name);
  delay(kCycleDelayMs);
}

void connectToWifi() {
  if (strlen(kWifiSsid) == 0) {
    Serial.println("ERROR: kWifiSsid is empty.");
    return;
  }

  Serial.printf("Connecting to Wi-Fi SSID '%s'", kWifiSsid);
  WiFi.mode(WIFI_STA);
  WiFi.begin(kWifiSsid, kWifiPassword);

  for (uint8_t attempt = 0;
       attempt < 40 && WiFi.status() != WL_CONNECTED;
       ++attempt) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Wi-Fi connected. IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.print("Wi-Fi connection failed. Status: ");
    Serial.println(WiFi.status());
  }
}

class ControllerConnection : public BLEServerCallbacks {
  void onConnect(BLEServer *) override {
    portENTER_CRITICAL(&bleLock);
    bleConnected = true;
    bleNotifyPending = true;
    portEXIT_CRITICAL(&bleLock);
  }

  void onDisconnect(BLEServer *server) override {
    portENTER_CRITICAL(&bleLock);
    bleConnected = false;
    bleCommandPending = false;
    bleMotion = Motion::Stop;
    portEXIT_CRITICAL(&bleLock);
    applyMotion(Motion::Stop);
    server->startAdvertising();
  }
};

class ControllerCommands : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) override {
    std::string bytes = characteristic->getValue();
    if (bytes.empty()) {
      return;
    }

    while (!bytes.empty() &&
           (bytes.back() == '\r' || bytes.back() == '\n' ||
            bytes.back() == ' ' || bytes.back() == '\t')) {
      bytes.pop_back();
    }
    if (bytes.empty()) {
      return;
    }

    Motion motion = Motion::Stop;
    char received = bytes.front();
    switch (received) {
      case 'F': case 'f': motion = Motion::Forward; break;
      case 'B': case 'b': motion = Motion::Backward; break;
      case 'L': case 'l': motion = Motion::Left; break;
      case 'R': case 'r': motion = Motion::Right; break;
      case 'S': case 's':
      case 'T': case 't':
      case '0': case 'X': case 'x':
        motion = Motion::Stop;
        break;
      default:
        return;
    }

    portENTER_CRITICAL(&bleLock);
    bleMotion = motion;
    bleCommandPending = true;
    snprintf(bleReceivedText, sizeof(bleReceivedText), "%c", received);
    bleNotifyPending = true;
    portEXIT_CRITICAL(&bleLock);
  }
};

void startBluetooth() {
  static ControllerConnection connectionCallbacks;
  static ControllerCommands commandCallbacks;

  BLEDevice::init(kBluetoothName);
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(&connectionCallbacks);

  BLEService *uart = server->createService(kUartService);
  txCharacteristic = uart->createCharacteristic(
      kUartTx, BLECharacteristic::PROPERTY_NOTIFY);
  txCharacteristic->addDescriptor(new BLE2902());
  BLECharacteristic *rxCharacteristic = uart->createCharacteristic(
      kUartRx,
      BLECharacteristic::PROPERTY_WRITE |
      BLECharacteristic::PROPERTY_WRITE_NR);
  rxCharacteristic->setCallbacks(&commandCallbacks);
  uart->start();

  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(kUartService);
  advertising->setScanResponse(true);
  BLEAdvertisementData scanResponse;
  scanResponse.setName(kBluetoothName);
  advertising->setScanResponseData(scanResponse);
  BLEDevice::startAdvertising();

  Serial.print("Bluetooth: advertising as ");
  Serial.println(kBluetoothName);
  Serial.println("Use a BLE UART app and service 6e400001-b5a3-f393-e0a9-e50e24dcca9e");
  Serial.println("Send F/B/L/R/S to RX characteristic 6e400002-b5a3-f393-e0a9-e50e24dcca9e");
}

void sendBluetoothStatus(const String &status) {
  if (!bleConnected || txCharacteristic == nullptr) {
    return;
  }
  txCharacteristic->setValue(status.c_str());
  txCharacteristic->notify();
  Serial.print("BLE TX: ");
  Serial.println(status);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println();
  Serial.println("ESP32 Wi-Fi motion/website test");

  configureMotor(kLeftEnable, kLeftInput1, kLeftInput2);
  configureMotor(kRightEnable, kRightInput1, kRightInput2);
  pinMode(kTrigger, OUTPUT);
  digitalWrite(kTrigger, LOW);
  pinMode(kEcho, INPUT);

  connectToWifi();
  startBluetooth();
  lastPingAt = millis() - kPingIntervalMs;
  Serial.print("Target URL: ");
  Serial.println(kWebsiteUrl);
}

void loop() {
  updateObstacleReading();

  if (bleConnected) {
    if (bleNotifyPending) {
      portENTER_CRITICAL(&bleLock);
      bleNotifyPending = false;
      portEXIT_CRITICAL(&bleLock);
      sendBluetoothStatus(String("READY command=") + (bleReceivedText[0] ? bleReceivedText : "-"));
    }
    if (bleCommandPending) {
      portENTER_CRITICAL(&bleLock);
      bleCommandPending = false;
      Motion command = bleMotion;
      portEXIT_CRITICAL(&bleLock);
      applyMotion(command);
      Serial.print("BLE RX command: ");
      Serial.println(motionName(command));
      sendBluetoothStatus(String("ACK ") + motionName(command));
      reportWebsiteCommand(motionName(command));
    } else {
      portENTER_CRITICAL(&bleLock);
      Motion activeCommand = bleMotion;
      portEXIT_CRITICAL(&bleLock);
      applyMotion(activeCommand);
    }
    delay(5);
    return;
  }

  applyMotion(Motion::Stop);
  delay(50);
}
