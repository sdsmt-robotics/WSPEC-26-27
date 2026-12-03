// ESP-NOW Controller Output - RECEIVER TEST (ESP32-S3)
// Listens for ESP-NOW packets from the handheld controller test code and prints
// the received inputs and signal strength (RSSI) to the Serial Monitor (115200 baud).
//
// Note for ESP32-S3: Enable "USB CDC On Boot" in Arduino IDE (Tools menu)
// if connected via the native USB port so Serial output appears.

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <iostream>
#include <iomanip>

const uint8_t  WIFI_CHANNEL = 1;           // Must match controller sender
const uint32_t PACKET_MAGIC = 0x57535043;  // "WSPC" - filters out stray traffic
const uint32_t TIMEOUT_MS = 500;         // Warn if no packet arrives within 500 ms

// Packet structure matching the handheld controller outputs.
// Note: Ensure the controller sender uses this exact same packed struct.
typedef struct __attribute__((packed)) {
    uint32_t magic;         // Must equal PACKET_MAGIC (0x57535043)
    uint32_t seq;           // Packet sequence counter
    int16_t  throttle;      // e.g., -1000 to +1000 (climb up / descend)
    int16_t  joystickX;     // Auxiliary stick X (-1000 to +1000)
    int16_t  joystickY;     // Auxiliary stick Y (-1000 to +1000)
    uint16_t buttons;       // Bitmask for controller buttons (e.g., E-stop, brake, mode)
    bool     estop;         // Dedicated Emergency Stop flag
} ControllerPacket;

// Thread-safe variables shared between the ESP-NOW Wi-Fi task and loop()
portMUX_TYPE dataMux = portMUX_INITIALIZER_UNLOCKED;
ControllerPacket latestPacket;
volatile int8_t   latestRssi = 0;
volatile uint32_t lastRxMillis = 0;
volatile bool     packetReady = false;

bool signalLostPrinted = false;

// Receive callback (supports both ESP32 Arduino Core v3.x and v2.x)
#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
    int8_t rssi = info->rx_ctrl->rssi;
#else
void onReceive(const uint8_t * mac, const uint8_t * data, int len) {
    int8_t rssi = 0;
#endif
    if (len != sizeof(ControllerPacket)) return;

    const ControllerPacket* incoming = (const ControllerPacket*)data;
    if (incoming->magic != PACKET_MAGIC) return;

    portENTER_CRITICAL(&dataMux);
    memcpy(&latestPacket, incoming, sizeof(ControllerPacket));
    latestRssi = rssi;
    lastRxMillis = millis();
    packetReady = true;
    portEXIT_CRITICAL(&dataMux);
}

void setup() {
    Serial.begin(115200);
    delay(1000);  // Allow native USB CDC on ESP32-S3 time to enumerate

    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);

    if (esp_now_init() != ESP_OK) {
        std::cout << "ERROR: ESP-NOW init failed" << std::endl;
        while (true) delay(1000);
    }

    esp_now_register_recv_cb(onReceive);

    std::cout << "=== WSPEC ESP32-S3 Controller Receiver Test ===" << std::endl;
    std::cout << "Receiver MAC Address: " << WiFi.macAddress().c_str() << std::endl;
    std::cout << "Listening on Wi-Fi Channel " << static_cast<int>(WIFI_CHANNEL)
        << " (Expected packet size: " << sizeof(ControllerPacket) << " bytes)" << std::endl;
    std::cout << "Waiting for controller packets...\n" << std::endl;
}

void loop() {
    uint32_t now = millis();

    // Check if a new packet has arrived
    if (packetReady) {
        ControllerPacket pkt;
        int8_t rssi;

        portENTER_CRITICAL(&dataMux);
        memcpy(&pkt, &latestPacket, sizeof(ControllerPacket));
        rssi = latestRssi;
        packetReady = false;
        portEXIT_CRITICAL(&dataMux);

        signalLostPrinted = false;

        std::cout << "Seq: " << std::left << std::setw(6) << pkt.seq
            << " | Throttle: " << std::setw(5) << pkt.throttle
            << " | JoyX: " << std::setw(5) << pkt.joystickX
            << " | JoyY: " << std::setw(5) << pkt.joystickY
            << " | Buttons: 0x" << std::right << std::hex << std::uppercase
            << std::setfill('0') << std::setw(4) << pkt.buttons
            << std::dec << std::setfill(' ')
            << " | E-STOP: " << (pkt.estop ? "ACTIVE" : "OK")
            << " | RSSI: " << static_cast<int>(rssi) << " dBm"
            << std::endl;
        return;
    }

    // Warn if signal drops out after receiving at least one packet
    portENTER_CRITICAL(&dataMux);
    uint32_t lastRx = lastRxMillis;
    portEXIT_CRITICAL(&dataMux);

    if (lastRx > 0 && !signalLostPrinted && (now - lastRx > TIMEOUT_MS)) {
        std::cout << "WARNING: Controller signal lost (no packets received in 500 ms)" << std::endl;
        signalLostPrinted = true;
    }
}
