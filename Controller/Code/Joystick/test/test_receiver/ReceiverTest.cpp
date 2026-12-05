
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <cstring>

// Communication constants
const uint8_t WIFI_CHANNEL = 1;
const uint32_t SERIAL_BAUD = 115200;
const int MAX_PACKET_SIZE = 64;
const int QUEUE_SIZE = 8;

const uint32_t PACKET_MAGIC = 0x52414E47;

struct __attribute__((packed)) RangePacket
{
    uint32_t magic;
    uint32_t seq;
    uint32_t senderMillis;
};
// Structure for storing received packets
struct ReceivedPacket
{
    int length;
    int bytesStored;
    int8_t rssi;
    uint8_t data[MAX_PACKET_SIZE];
};

// Queue for processing received packets
QueueHandle_t receiveQueue = nullptr;

// ESP-NOW receiving callback
void onDataReceived(const esp_now_recv_info_t* info,
                    const uint8_t* data,
                    int len)
{
    if (info == nullptr || info->rx_ctrl == nullptr ||
        data == nullptr || len <= 0)
    {
        return;
    }

    ReceivedPacket packet{};

    // Store packet information
    packet.length = len;
    packet.rssi = info->rx_ctrl->rssi;

    // Prevent writing outside the array
    packet.bytesStored = min(len, MAX_PACKET_SIZE);

    // Copy received data into the packet
    memcpy(packet.data, data, packet.bytesStored);

    // Place the packet into the queue
    xQueueSend(receiveQueue, &packet, 0);
}

void setup()
{
    // Initialize serial communication
    Serial.begin(SERIAL_BAUD);
    delay(500);
    Serial.println("Receiver Tester v1.1");
    
    // Configure ESP32 as a Wi-Fi station
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();

    // Configure the Wi-Fi channel
    if (esp_wifi_set_channel(WIFI_CHANNEL,
                             WIFI_SECOND_CHAN_NONE) != ESP_OK)
    {
        Serial.println("Wi-Fi channel configuration failed.");
        return;
    }

    // Display receiver MAC address
    uint8_t mac[6] = {};

    esp_err_t result = esp_wifi_get_mac(WIFI_IF_STA, mac);

    if (result == ESP_OK)
    {
        Serial.printf("Receiver MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  mac[0], mac[1], mac[2],
                  mac[3], mac[4], mac[5]);
    }
    else
    {
        Serial.print("MAC retrieval failed: ");
        Serial.println(esp_err_to_name(result));
    }
    // Initialize ESP-NOW
    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW initialization failed.");
        return;
    }

    Serial.println("ESP-NOW initialized successfully.");

    // Create the packet queue
    receiveQueue = xQueueCreate(QUEUE_SIZE,
                               sizeof(ReceivedPacket));

    if (receiveQueue == nullptr)
    {
        Serial.println("Queue creation failed.");
        return;
    }

    // Register the receiving callback
    if (esp_now_register_recv_cb(onDataReceived) != ESP_OK)
    {
        Serial.println("Callback registration failed.");
        return;
    }

    Serial.println("Receiver ready.");
    Serial.println("Waiting for incoming packets...");
}

void loop()
{
    ReceivedPacket packet;

    // Verify the queue exists
    if (receiveQueue == nullptr)
    {
        delay(1000);
        return;
    }

    // Check for incoming packets
    if (xQueueReceive(receiveQueue, &packet,
                      pdMS_TO_TICKS(100)) == pdTRUE)
    {
        Serial.println("Packet received!");

        // Display packet size
        Serial.print("Packet size: ");
        Serial.print(packet.length);
        Serial.println(" bytes");

        // Display signal strength
        Serial.print("RSSI: ");
        Serial.print(static_cast<int>(packet.rssi));
        Serial.println(" dBm");

        // Display raw packet data
        Serial.print("Data: ");

        for (int i = 0; i < packet.bytesStored; i++)
        {
            Serial.printf("%02X ",
                          static_cast<unsigned int>(packet.data[i]));
        }

        Serial.println();

        // Report truncated packets
        if (packet.length > packet.bytesStored)
        {
            Serial.println("Packet data truncated.");
        }
        // Check for a range test packet
        if (packet.length == sizeof(RangePacket))
        {
            RangePacket rangePacket;

            memcpy(&rangePacket, packet.data, sizeof(RangePacket));

            if (rangePacket.magic == PACKET_MAGIC)
            {
                Serial.println("Valid range test packet.");

                Serial.print("Sequence: ");
                Serial.println(rangePacket.seq);

                Serial.print("Sender uptime: ");
                Serial.print(rangePacket.senderMillis);
                Serial.println(" ms");
            }
        }
        Serial.println("------------------------");
    }
}
