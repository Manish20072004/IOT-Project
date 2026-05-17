#define BLYNK_TEMPLATE_ID "TMPL3rHGKDjbw"
#define BLYNK_TEMPLATE_NAME "Baby Monitoring"
#define BLYNK_AUTH_TOKEN "LCqmB0scAdb8v_1Sl7hH3EkqbbebZUlN"

#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "driver/i2s.h"

/******** WIFI ********/
char ssid[] = "iot baby";
char pass[] = "123123123";

/******** LCD ********/
LiquidCrystal_I2C lcd(0x27, 16, 2);

/******** PINS ********/
#define GAS_PIN 32
#define RELAY_PIN 27
#define BUZZER_PIN 14

/******** I2S MIC ********/
#define I2S_WS 25
#define I2S_SCK 26
#define I2S_SD 34
#define I2S_PORT I2S_NUM_0

#define BUFFER_LEN 128
int16_t micBuffer[BUFFER_LEN];

/******** THRESHOLDS ********/
int mosquitoThreshold = 250;
int gasThreshold = 120;

/******** FLAGS ********/
bool mosquitoActive = false;
bool gasAlertSent = false;
unsigned long sprayTimer = 0;

/******** GSM ********/
HardwareSerial sim800(2);

/******** I2S INIT ********/
void initI2SMic() {

  i2s_config_t config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = 16000,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_I2S,
    .dma_buf_count = 4,
    .dma_buf_len = BUFFER_LEN,
    .use_apll = false
  };

  i2s_pin_config_t pins = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = -1,
    .data_in_num = I2S_SD
  };

  i2s_driver_install(I2S_PORT, &config, 0, NULL);
  i2s_set_pin(I2S_PORT, &pins);
}

/******** WIFI ********/
void connectWiFi() {

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);

  Serial.print("Connecting WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected");
}

/******** SMS ********/
void sendSMS(String msg) {

  sim800.println("AT+CMGF=1");
  delay(500);

  sim800.println("AT+CMGS=\"+918098737527\"");
  delay(500);

  sim800.print(msg);
  sim800.write(26);
}

/******** SAFE ADC READ ********/
int readGasSensor() {
  return analogRead(GAS_PIN); // safe if used alone
}

/******** SETUP ********/
void setup() {

  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(RELAY_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  lcd.init();
  lcd.backlight();
  lcd.print("Baby Monitor");

  connectWiFi();
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  initI2SMic();

  sim800.begin(9600, SERIAL_8N1, 16, 17);

  delay(1500);
  lcd.clear();
}

/******** LOOP ********/
void loop() {

  Blynk.run();

  /* MIC READ */
  size_t bytesRead;
  i2s_read(I2S_PORT, micBuffer, sizeof(micBuffer), &bytesRead, 10);

  long sum = 0;
  int samples = bytesRead / 2;

  for (int i = 0; i < samples; i++) {
    sum += abs(micBuffer[i]);
  }

  int soundLevel = sum / samples;

  /* GAS SENSOR */
  int g = readGasSensor();
  int gasValue = g/10;

  /* LCD */
  lcd.setCursor(0, 0);
  lcd.print("S:");
  lcd.print(soundLevel);
  lcd.print(" G:");
  lcd.print(gasValue);
  lcd.print("   ");

  /* BLYNK */
  Blynk.virtualWrite(V0, soundLevel);
  Blynk.virtualWrite(V1, gasValue);

  /* MOSQUITO */
  if (soundLevel > mosquitoThreshold && !mosquitoActive) {
    mosquitoActive = true;
    digitalWrite(RELAY_PIN, HIGH);
    sprayTimer = millis();
  }

  if (mosquitoActive && millis() - sprayTimer > 5000) {
    digitalWrite(RELAY_PIN, LOW);
    mosquitoActive = false;
  }

  /* GAS ALERT */
  if (gasValue > gasThreshold) {
    digitalWrite(BUZZER_PIN, HIGH);
    lcd.setCursor(0, 1);
    lcd.print("level abormal");

    if (!gasAlertSent) {
      
      sendSMS("ALERT - Chemical Level Abnormal, Need attention");
      gasAlertSent = true;
    }
  } else {
    digitalWrite(BUZZER_PIN, LOW);
    lcd.setCursor(0, 1);
    lcd.print("                ");
    gasAlertSent = false;
  }

  delay(500);
}