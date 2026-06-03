#include "exit.h"
#include "key.h"
#include "led.h"
#include "relay.h"
#include "ws2812.h"
#include <Wire.h>
#include <U8g2lib.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <WiFi.h>
#include <Preferences.h>

#define ONE_WIRE_BUS 10

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

#define I2C_SDA 4
#define I2C_SCL 5
U8G2_SH1106_128X64_VCOMH0_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

#define LONG_PRESS_THRESHOLD 2000
#define LIGHT_PIN 1
#define LIGHT_THRESHOLD_LUX 300
#define TEMP_THRESHOLD_C 30

uint8_t auto_mode = 1;
float lastTempC = 0;

void print_wifi_info() {
  Serial.println("连接成功");
  Serial.print("  IP: "); Serial.println(WiFi.localIP());
  Serial.print("  MAC: "); Serial.println(WiFi.macAddress());
  Serial.print("  路由器: "); Serial.println(WiFi.SSID());
  u8g2.clearBuffer();
  u8g2.setCursor(0, 11); u8g2.print("WiFi已连接");
  u8g2.setCursor(0, 22); u8g2.print(WiFi.localIP().toString().c_str());
  u8g2.setCursor(0, 33); u8g2.print(WiFi.SSID().c_str());
  u8g2.sendBuffer();
  delay(2000);
}

enum {
  WIFI_IDLE,
  WIFI_AUTO_CONNECT,
  WIFI_WAIT_SCAN,
  WIFI_ASK_SSID,
  WIFI_ASK_PASS,
  WIFI_CONNECTING,
  WIFI_CONNECTED,
} wifi_state = WIFI_AUTO_CONNECT;

static String wifi_ssid, wifi_pass;
static int wifi_scan_n = 0;
static unsigned long wifi_timer = 0;

void set_ws2812_wifi() {
  if (WiFi.status() == WL_CONNECTED) {
    ws2812_set_all(0, 255, 0);
  } else {
    ws2812_set_all(255, 0, 0);
  }
  ws2812_show();
}

void wifi_start_auto() {
  Preferences prefs;
  prefs.begin("wifi", true);
  String s = prefs.getString("ssid", "");
  String p = prefs.getString("pass", "");
  prefs.end();
  if (s.length() > 0) {
    Serial.print("自动连接 "); Serial.println(s);
    WiFi.begin(s.c_str(), p.c_str());
    wifi_timer = millis();
    wifi_state = WIFI_AUTO_CONNECT;
  } else {
    wifi_start_scan();
  }
}

void wifi_start_scan() {
  Serial.println("扫描WiFi...");
  WiFi.scanNetworks(true);
  wifi_state = WIFI_WAIT_SCAN;
  wifi_timer = millis();
}

void wifi_process() {
  switch (wifi_state) {
    case WIFI_AUTO_CONNECT:
      if (WiFi.status() == WL_CONNECTED) {
        wifi_state = WIFI_CONNECTED;
        print_wifi_info();
        set_ws2812_wifi();
      } else if (millis() - wifi_timer > 3000) {
        Serial.println("自动连接超时，自动扫描附近WiFi...");
        wifi_start_scan();
      }
      break;

    case WIFI_WAIT_SCAN: {
      int n = WiFi.scanComplete();
      if (n >= 0) {
        wifi_scan_n = n;
        Serial.println();
        Serial.print("发现 "); Serial.print(n); Serial.println(" 个网络");
        for (int i = 0; i < n; i++) {
          Serial.print("["); Serial.print(i); Serial.print("] ");
          Serial.print(WiFi.SSID(i));
          Serial.print("  RSSI:"); Serial.print(WiFi.RSSI(i));
          Serial.print("  CH:"); Serial.println(WiFi.channel(i));
        }
        Serial.println("输入序号选网:");
        wifi_state = WIFI_ASK_SSID;
      } else if (n == -2) {
        wifi_start_scan();
      } else if (millis() - wifi_timer > 10000) {
        Serial.println("扫描超时");
        WiFi.scanDelete();
        wifi_start_scan();
      }
      break;
    }

    case WIFI_CONNECTING:
      if (WiFi.status() == WL_CONNECTED) {
        Preferences prefs;
        prefs.begin("wifi", false);
        prefs.putString("ssid", wifi_ssid);
        prefs.putString("pass", wifi_pass);
        prefs.end();
        wifi_state = WIFI_CONNECTED;
        print_wifi_info();
        set_ws2812_wifi();
      } else if (millis() - wifi_timer > 15000) {
        Serial.println("密码错误或连接超时，重新输入密码:");
        wifi_state = WIFI_ASK_PASS;
        set_ws2812_wifi();
      }
      break;

    case WIFI_CONNECTED:
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi断线，自动扫描...");
        wifi_start_scan();
        set_ws2812_wifi();
      }
      break;

    default:
      break;
  }
}

void wifi_send_cmd(const String &line) {
  if (line == "q" || line == "Q" || line == "exit") {
    WiFi.scanDelete();
    wifi_start_scan();
    return;
  }

  int v = line.toInt();

  switch (wifi_state) {
    case WIFI_ASK_SSID:
      if (v >= 0 && v < wifi_scan_n) {
        wifi_ssid = WiFi.SSID(v);
        WiFi.scanDelete();
        Serial.print("已选择: "); Serial.println(wifi_ssid);
        Serial.println("输入密码:");
        wifi_state = WIFI_ASK_PASS;
      } else {
        Serial.println("序号无效");
      }
      break;

    case WIFI_ASK_PASS:
      if (line.length() > 0) {
        wifi_pass = line;
        Serial.print("正在连接 "); Serial.println(wifi_ssid);
        WiFi.begin(wifi_ssid.c_str(), wifi_pass.c_str());
        wifi_timer = millis();
        wifi_state = WIFI_CONNECTING;
        set_ws2812_wifi();
      }
      break;

    default:
      break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("=== System Starting ===");

  exit_init();
  sensors.begin();
  Wire.begin(I2C_SDA, I2C_SCL);
  u8g2.begin();
  u8g2.setContrast(0x60);
  u8g2.setPowerSave(0);
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.enableUTF8Print();

  ws2812_init();
  for (int i = 0; i < 6; i++) {
    uint8_t c[][3] = {{255,0,0},{255,255,0},{0,255,0},{0,255,255},{0,0,255},{255,0,255}};
    ws2812_set_all(c[i][0], c[i][1], c[i][2]);
    ws2812_show();
    delay(120);
  }

  wifi_start_auto();

  delay(200);
  Serial.println("System initialization complete!");
}

void handle_serial() {
  static String buf;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      buf.trim();
      if (buf == "wifi") {
        if (wifi_state >= WIFI_WAIT_SCAN && wifi_state <= WIFI_ASK_PASS) {
          WiFi.scanDelete();
          WiFi.disconnect(true);
        } else if (WiFi.status() == WL_CONNECTED) {
          WiFi.disconnect();
          Preferences prefs;
          prefs.begin("wifi", false);
          prefs.remove("ssid");
          prefs.remove("pass");
          prefs.end();
        }
        set_ws2812_wifi();
        wifi_start_scan();
      } else if (buf.length() > 0) {
        wifi_send_cmd(buf);
      }
      buf = "";
    } else {
      buf += c;
    }
  }
}

void loop() {
  wifi_process();
  handle_key1();
  handle_key2();
  handle_serial();
  update_outputs();
  set_ws2812_wifi();
  delay(10);
}

void handle_key1() {
  uint8_t current = KEY1;
  
  if (current == 1) {
    if (!system_enabled) {
      system_enabled = 1;
      auto_mode = 1;
      function_mode = 0;
      Serial.println("[KEY1] System ENABLED");
      Serial.println(">>> Mode: AUTO");
    }
  } else {
    if (system_enabled) {
      system_enabled = 0;
      Serial.println("[KEY1] System DISABLED");
    }
  }
}

void handle_key2() {
  static uint8_t key2_last = 0;
  static unsigned long key2_press_time = 0;
  static uint8_t long_press_triggered = 0;
  
  uint8_t current = KEY2;
  
  if (current != key2_last) {
    if (current == 1) {
      key2_press_time = millis();
      long_press_triggered = 0;
    } else {
      if (!long_press_triggered && system_enabled && !auto_mode) {
        function_mode = (function_mode + 1) % 4;
        Serial.print("[KEY2] Short press - Manual State: ");
        Serial.print(function_mode);
        Serial.println(" (incremented)");
      }
    }
    key2_last = current;
  }
  
  if (current == 1 && !long_press_triggered && system_enabled) {
    unsigned long press_duration = millis() - key2_press_time;
    if (press_duration >= LONG_PRESS_THRESHOLD) {
      long_press_triggered = 1;
      auto_mode = !auto_mode;
      Serial.print("[KEY2] Long press detected: ");
      Serial.print(press_duration);
      Serial.println(" ms");
      if (auto_mode) {
        Serial.println(">>> Mode changed to: 切换到自动");
      } else {
        Serial.println(">>> Mode changed to: 切换到手动");
      }
    }
  }
}

void update_outputs() {
  if (system_enabled) {
    if (auto_mode) {
      int lightVal = analogRead(LIGHT_PIN);
      int invADC = 4095 - lightVal;
      float lux = (float)invADC * invADC / 30000.0;
      float lightV = lightVal * (3.3 / 4095.0);
      static unsigned long lastPrint = 0;
      if (millis() - lastPrint >= 1000) {
        lastPrint = millis();
        sensors.requestTemperatures();
        lastTempC = sensors.getTempCByIndex(0);
        Serial.print("光敏ADC: "); Serial.print(lightVal);
        Serial.print(" | 温度: "); Serial.print(lastTempC, 1);
        Serial.print(" C|电压: "); Serial.print(lightV, 2); Serial.println(" V");
        u8g2.clearBuffer();
        u8g2.setCursor(0, 11); u8g2.print("模式:自动  总闸:开");
        u8g2.setCursor(0, 22); u8g2.print("WIFI:"); u8g2.print(WiFi.status() == WL_CONNECTED ? "有" : "无");
        u8g2.setCursor(0, 33); u8g2.print("光照: "); u8g2.print((int)lux); u8g2.print("/"); u8g2.print(LIGHT_THRESHOLD_LUX);
        u8g2.setCursor(0, 44); u8g2.print("温度: "); u8g2.print(lastTempC, 1); u8g2.print("/"); u8g2.print(TEMP_THRESHOLD_C);
        u8g2.setCursor(0, 55); u8g2.print("灯:");
        u8g2.setCursor(36, 55); u8g2.print(lux < LIGHT_THRESHOLD_LUX ? "开" : "关");
        u8g2.setCursor(72, 55); u8g2.print("风扇:");
        u8g2.setCursor(108, 55); u8g2.print(lastTempC > TEMP_THRESHOLD_C ? "开" : "关");
        u8g2.sendBuffer();
      }
      LED(lux < LIGHT_THRESHOLD_LUX ? HIGH : LOW);
      relay_control(lastTempC > TEMP_THRESHOLD_C ? HIGH : LOW);
    } else {
      static unsigned long lastDisp = 0;
      if (millis() - lastDisp >= 1000) {
        lastDisp = millis();
        u8g2.clearBuffer();
        u8g2.setCursor(0, 11); u8g2.print("模式:手动  总闸:开");
        u8g2.setCursor(0, 22); u8g2.print("WIFI:"); u8g2.print(WiFi.status() == WL_CONNECTED ? "有" : "无");
        {
          int v = analogRead(LIGHT_PIN);
          int inv = 4095 - v;
          float lx = (float)inv * inv / 30000.0;
          u8g2.setCursor(0, 33); u8g2.print("光照: "); u8g2.print((int)lx); u8g2.print("/"); u8g2.print(LIGHT_THRESHOLD_LUX);
        }
        u8g2.setCursor(0, 44); u8g2.print("温度: "); u8g2.print(lastTempC, 1); u8g2.print("/"); u8g2.print(TEMP_THRESHOLD_C);
        u8g2.setCursor(0, 55); u8g2.print("灯:");
        u8g2.setCursor(36, 55); u8g2.print(digitalRead(6) ? "开" : "关");
        u8g2.setCursor(72, 55); u8g2.print("风扇:");
        u8g2.setCursor(108, 55); u8g2.print(digitalRead(7) ? "开" : "关");
        u8g2.sendBuffer();
      }
      switch (function_mode) {
        case 0: {
          LED(LOW);
          relay_control(LOW);
          break;
        }
        case 1: {
          LED(LOW);
          relay_control(HIGH);
          break;
        }
        case 2: {
          LED(HIGH);
          relay_control(LOW);
          break;
        }
        case 3: {
          LED(HIGH);
          relay_control(HIGH);
          break;
        }
      }
    }
  } else {
    LED(LOW);
    relay_control(LOW);
    static unsigned long lastDisp = 0;
    if (millis() - lastDisp >= 1000) {
      lastDisp = millis();
      u8g2.clearBuffer();
      u8g2.setCursor(0, 11); u8g2.print("总闸:关");
      u8g2.setCursor(0, 22); u8g2.print("WIFI:"); u8g2.print(WiFi.status() == WL_CONNECTED ? "有" : "无");
      u8g2.setCursor(0, 44); u8g2.print("系统关闭");
      u8g2.sendBuffer();
    }
  }
}
