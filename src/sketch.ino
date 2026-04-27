#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

#include <SPI.h>
#include <MFRC522.h>
#include <ESP32Servo.h>
#include <HTTPClient.h>
#include <WebServer.h>

// ================= PIN =================

#define SS_PIN 5
#define RST_PIN 22
#define BUZZER_PIN 12
#define RELAY_PIN 13

// ================= RFID + Servo =================

MFRC522 rfid(SS_PIN, RST_PIN);
Servo servo;

// ================= WIFI =================

const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ================= TELEGRAM =================

#define BOTtoken "8706145133:AAHoAVvzjpAnYhYSVpzuWWfydmrC55RfWoE"
#define CHAT_ID "5025593308"

WiFiClientSecure client;
UniversalTelegramBot bot(BOTtoken, client);

// ================= SERVER =================

WebServer server(80);

// ================= UID hợp lệ =================

String uidHopLe[] = {
  "1 2 3 4",
  "AA BB CC DD"
};

int soLuongUID = 2;

// ================= DOOR CONTROL =================

bool doorOpen = false;
unsigned long doorOpenTime = 0;

void openDoor() {

  if (!doorOpen) {

    servo.write(90);

    Serial.println("Door opened");

    doorOpen = true;

    doorOpenTime = millis();
  }
}

void updateDoor() {

  if (doorOpen &&
      millis() - doorOpenTime > 5000) {

    servo.write(0);

    Serial.println("Door closed");

    doorOpen = false;
  }
}

// ================= BUZZER =================

void beepSuccess() {

  digitalWrite(BUZZER_PIN, HIGH);
  delay(200);
  digitalWrite(BUZZER_PIN, LOW);
}

void beepError() {

  for (int i = 0; i < 3; i++) {

    digitalWrite(BUZZER_PIN, HIGH);
    delay(200);
    digitalWrite(BUZZER_PIN, LOW);
    delay(200);
  }
}

// ================= TELEGRAM =================

void sendTelegram(String message) {

  bot.sendMessage(
    CHAT_ID,
    message,
    ""
  );
}

// ================= CHECK UID =================

bool kiemTraUID(String uid) {

  for (int i = 0;
       i < soLuongUID;
       i++) {

    if (uid == uidHopLe[i])
      return true;
  }

  return false;
}

// ================= SEND CLOUD =================

void sendToCloud(
  String uid,
  String status
) {

  if (WiFi.status() == WL_CONNECTED) {

    WiFiClient client;
    HTTPClient http;

    uid.replace(" ", "%20");
    status.replace(" ", "%20");

    String url =
      "http://a8cb-203-162-196-65.ngrok-free.app/insert.php?uid=" +
      uid +
      "&status=" +
      status;

    http.begin(client, url);

    http.addHeader(
      "ngrok-skip-browser-warning",
      "true"
    );

    int code = http.GET();

    Serial.print(
      "HTTP Response: "
    );

    Serial.println(code);

    http.end();
  }
}

// ================= FACEID COMMAND =================

unsigned long lastCheckTime = 0;
const int checkInterval = 2000;

void checkOpenCommand() {

  if (millis() - lastCheckTime <
      checkInterval)
    return;

  lastCheckTime = millis();

  if (WiFi.status() ==
      WL_CONNECTED) {

    WiFiClient client;
    HTTPClient http;

    String url =
      "http://a8cb-203-162-196-65.ngrok-free.app/check_open.php";

    http.begin(client, url);

    http.addHeader(
      "ngrok-skip-browser-warning",
      "true"
    );

    int code = http.GET();

    if (code == 200) {

      String response =
        http.getString();

      if (response == "OPEN") {

        Serial.println(
          "FaceID OPEN"
        );

        openDoor();
      }
    }

    http.end();
  }
}

// ================= RFID =================

void handleRFID() {

  if (!rfid.PICC_IsNewCardPresent())
    return;

  if (!rfid.PICC_ReadCardSerial())
    return;

  String uid = "";

  for (byte i = 0;
       i < rfid.uid.size;
       i++) {

    uid +=
      String(
        rfid.uid.uidByte[i],
        HEX
      );

    if (i <
        rfid.uid.size - 1)
      uid += " ";
  }

  uid.toUpperCase();

  Serial.print("UID: ");
  Serial.println(uid);

  if (kiemTraUID(uid)) {

    Serial.println(
      "Access Granted"
    );

    beepSuccess();

    openDoor();

    sendTelegram(
      "Access Granted\nUID: " +
      uid
    );

    sendToCloud(
      uid,
      "Access"
    );

  }

  else {

    Serial.println(
      "Access Denied"
    );

    beepError();

    sendTelegram(
      "Access Denied\nUID: " +
      uid
    );

    sendToCloud(
      uid,
      "Denied"
    );
  }
}

// ================= WEB ROUTE =================

void handleOpen() {

  Serial.println(
    "Open via HTTP"
  );

  openDoor();

  server.send(
    200,
    "text/plain",
    "OK"
  );
}

void setupServer() {

  server.on(
    "/open",
    handleOpen
  );

  server.begin();

  Serial.println(
    "WebServer ready"
  );
}

// ================= WIFI =================

void connectWiFi() {

  WiFi.begin(
    ssid,
    password
  );

  Serial.print(
    "Connecting WiFi"
  );

  while (WiFi.status()
         != WL_CONNECTED) {

    delay(500);

    Serial.print(".");
  }

  Serial.println();
  Serial.println(
    "WiFi connected"
  );

  Serial.print(
    "IP: "
  );

  Serial.println(
    WiFi.localIP()
  );
}

// ================= SETUP =================

void setup() {

  Serial.begin(115200);

  pinMode(
    BUZZER_PIN,
    OUTPUT
  );

  SPI.begin();

  rfid.PCD_Init();

  servo.attach(
    RELAY_PIN
  );

  servo.write(0);

  client.setInsecure();

  connectWiFi();

  setupServer();

  sendTelegram(
    "Smart Lock Started"
  );

  Serial.println(
    "Scan RFID..."
  );
}

// ================= LOOP =================

void loop() {

  server.handleClient();

  checkOpenCommand();

  handleRFID();

  updateDoor();
}