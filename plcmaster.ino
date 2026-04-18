#include <WiFi.h>
#include <ModbusIP_ESP8266.h>
#include "HUSKYLENS.h"

// กำหนดขา Serial2 สำหรับคุยกับ HuskyLens
#define RXD2 16  // สายสัญญาณจาก HuskyLens (TX สีเขียว/น้ำเงิน)
#define TXD2 17  // สายสัญญาณจาก HuskyLens (RX สีเหลือง/ขาว)

HUSKYLENS huskylens;
ModbusIP mb; // สร้างออบเจ็กต์ Modbus

// ตัวแปรเก็บหมายเลขเป้าชกปัจจุบัน (1-6) หรือ 0 ถ้าไม่เจอ
uint16_t currentTarget = 0; 

// ---------------- ตั้งค่า Network ตรงนี้ ----------------
const char* ssid = "realme 13 5G";      // เปลี่ยนเป็นชื่อ WiFi ของคุณ
const char* password = "palm1234";  // เปลี่ยนเป็นรหัสผ่าน WiFi

// กำหนด IP ของ ESP32 (Fix IP) และเป้าหมาย (PLC)
IPAddress local_IP(10, 35, 43, 87);     // IP ของ ESP32
IPAddress gateway(10, 35, 43, 1);       // IP ของเร้าเตอร์ (Gateway)
IPAddress subnet(255, 255, 255, 0);
IPAddress plc_IP(10, 35, 43, 10);       // IP ของ PLC
// --------------------------------------------------

void setup() {
    Serial.begin(115200);
    
    // 1. ตั้งค่า Fix IP ให้ ESP32
    if (!WiFi.config(local_IP, gateway, subnet)) {
        Serial.println("STA Failed to configure");
    }

    // 2. เริ่มต้นการเชื่อมต่อ WiFi
    WiFi.begin(ssid, password);
    Serial.print("Connecting to WiFi");
    while (WiFi.status() != WL_CONNECTED) { 
        delay(500); 
        Serial.print("."); 
    }
    Serial.println("\nWiFi Connected!");
    Serial.print("ESP32 IP Address: ");
    Serial.println(WiFi.localIP());

    // 3. เริ่มต้นการทำงานของ HuskyLens
    Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2);
    while (!huskylens.begin(Serial2)) {
        Serial.println("HuskyLens not found! Please check connections.");
        delay(500);
    }
    Serial.println("HuskyLens Connected!");

    // 4. เริ่มต้น Modbus ในโหมด Client (Master เพื่อไปสั่ง PLC)
    mb.client(); 
}

void loop() {
    // 5. ให้ Modbus ทำงานในพื้นหลัง
    mb.task(); 

    // 6. ตรวจสอบว่า ESP32 เชื่อมต่อ Modbus TCP กับ PLC หรือยัง
    if (!mb.isConnected(plc_IP)) {
        mb.connect(plc_IP); // พยายามเชื่อมต่อไปที่ PLC (Port 502 อัตโนมัติ)
        Serial.println("Connecting Modbus to PLC...");
        delay(1000);
    } else {
        // 7. ถ้าเชื่อมต่อ PLC สำเร็จ ให้ดึงข้อมูลจาก HuskyLens
        if (huskylens.request() && huskylens.available()) {
            HUSKYLENSResult result = huskylens.read();
            
            // เช็คว่าตรวจเจอ ID 1 (แสงสีน้ำเงิน)
            if (result.ID == 1) { 
                int x = result.xCenter; 
                int y = result.yCenter; 
                
                // --- ลอจิกแยก 6 โซนเป้าชก ---
                if (x < 160) {  
                    if (y < 80) { currentTarget = 1; }      // ซ้ายบน
                    else if (y < 160) { currentTarget = 3; } // ซ้ายกลาง
                    else { currentTarget = 5; }             // ซ้ายล่าง
                } else {
                    if (y < 80) { currentTarget = 2; }      // ขวาบน
                    else if (y < 160) { currentTarget = 4; } // ขวากลาง
                    else { currentTarget = 6; }             // ขวาล่าง
                }

                Serial.print("X: "); Serial.print(x);
                Serial.print(" | Y: "); Serial.print(y);
                Serial.print(" --> Target: "); Serial.println(currentTarget);
                
                // 8. ส่งค่าไปยัง PLC ที่ Address 100 (จะไปเข้า D100 อัตโนมัติ)
                mb.writeHreg(plc_IP, 100, currentTarget); 
            }
        } else {
            // ถ้าไม่เจอแสงเลย หรือเป้าดับไปแล้ว ให้ส่งค่า 0 ไปที่ PLC หุ่นจะได้ไม่ต่อยลม
            currentTarget = 0;
            mb.writeHreg(plc_IP, 100, currentTarget); 
        }
    }
    
    delay(50); // หน่วงเวลาเล็กน้อยให้บอร์ดส่งข้อมูลได้เสถียร
}