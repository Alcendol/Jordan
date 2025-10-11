#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include "DHT11.h"

// ====== CONFIG ======
const int servoPinUtama = 2;      // Servo utama (naik/turun jemuran)
const int servoPinPenutup = 4;   // Servo penutup kain (ganti nanti)
const int sensorHujanPin = 14;    // Sensor hujan
const int dhtPin = 25;            // DHT11

// ====== OBJECTS ======
Servo servoUtama;
Servo servoPenutup;
DHT11 dht11(dhtPin);
WebServer server(80);

// ====== WIFI ======
const char* ssid     = "QuasQuasWex";
const char* password = "Hindergas";

// ====== STATE ======
bool isRaining = false;
bool wasRaining = false;
float g_temperature = NAN;
float g_humidity = NAN;

// ====== SERVO CONSTANTS ======
const int STOP = 90;
const int PUTAR_NAIK = 180;
const int PUTAR_TURUN = 0;
const unsigned long DURASI_GERAK_MS = 3000;  // lama servo bergerak per event (3 detik)

// ====== WEB PAGE ======
void handleRoot() {
  String html = R"rawliteral(
  <!DOCTYPE html>
  <html>
  <head>
    <meta charset="UTF-8" />
    <meta name="viewport" content="width=device-width,initial-scale=1">
    <title>ESP32 Jemuran Otomatis (Continuous)</title>
    <style>
      body { font-family: Arial, sans-serif; background:#f4f6f9; text-align:center; padding:20px; }
      .card { display:inline-block; background:white; border-radius:10px; padding:20px; margin:10px; box-shadow:0 4px 10px rgba(0,0,0,0.1); width:220px; }
      .label { color:#555; margin-top:8px; }
      .value { font-size:24px; font-weight:700; color:#0066cc; }
      .status-ok { color:green; font-weight:700; }
      .status-alert { color:red; font-weight:700; }
    </style>
    <script crossorigin src="https://unpkg.com/react@18/umd/react.development.js"></script>
    <script crossorigin src="https://unpkg.com/react-dom@18/umd/react-dom.development.js"></script>
    <script src="https://unpkg.com/babel-standalone@6/babel.min.js"></script>
  </head>
  <body>
    <h1>☀️ ESP32 Jemuran Otomatis</h1>
    <div id="root"></div>
    <script type="text/babel">
      const { useState, useEffect } = React;
      function Card({label, value, statusClass}) {
        return (
          <div className="card">
            <div className={"value " + (statusClass || "")}>{value}</div>
            <div className="label">{label}</div>
          </div>
        );
      }
      function App() {
        const [data, setData] = useState({});
        async function fetchData() {
          const res = await fetch('/data', {cache:"no-store"});
          const j = await res.json();
          setData(j);
        }
        useEffect(() => { fetchData(); const id = setInterval(fetchData, 1000); return ()=>clearInterval(id); }, []);
        return (
          <div>
            <Card label="Temperature" value={data.temperature ? data.temperature + ' °C' : '—'} />
            <Card label="Humidity" value={data.humidity ? data.humidity + ' %' : '—'} />
            <Card label="Rain Sensor" value={data.rain ? 'RAINING' : 'CLEAR'} statusClass={data.rain ? 'status-alert' : 'status-ok'} />
          </div>
        );
      }
      ReactDOM.createRoot(document.getElementById('root')).render(<App />);
    </script>
  </body>
  </html>
  )rawliteral";
  server.send(200, "text/html", html);
}

// ====== JSON DATA ======
void handleData() {
  String json = "{";
  json += "\"temperature\":" + String(g_temperature, 2) + ",";
  json += "\"humidity\":" + String(g_humidity, 2) + ",";
  json += "\"rain\":" + String(isRaining ? "true" : "false") + ",";
  json += "\"ip\":\"" + WiFi.localIP().toString() + "\"}";
  server.send(200, "application/json", json);
}

// ====== SETUP ======
void setup() {
  Serial.begin(115200);
  pinMode(sensorHujanPin, INPUT);
  servoUtama.attach(servoPinUtama, 500, 2500);
  servoPenutup.attach(servoPinPenutup, 500, 2500);

  // WiFi connect
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected: " + WiFi.localIP().toString());

  // routes
  server.on("/", handleRoot);
  server.on("/data", HTTP_GET, handleData);
  server.begin();

  servoUtama.write(STOP);
  servoPenutup.write(STOP);
}

// ====== LOOP ======
void loop() {
  server.handleClient();

  // baca sensor DHT
  g_temperature = dht11.readTemperature();
  g_humidity = dht11.readHumidity();

  // baca sensor hujan
  int rainValue = digitalRead(sensorHujanPin);
  isRaining = (rainValue == LOW); // tergantung modul

  // deteksi perubahan status hujan
  if (isRaining != wasRaining) {
    if (isRaining) {
      Serial.println("🌧️ Hujan terdeteksi - menurunkan jemuran & membuka penutup...");

      // Servo utama: turunkan jemuran
      servoUtama.write(PUTAR_TURUN);
      delay(DURASI_GERAK_MS);
      servoUtama.write(STOP);

      // Servo penutup: buka kain
      servoPenutup.write(PUTAR_TURUN);
      delay(DURASI_GERAK_MS);
      servoPenutup.write(STOP);
    } else {
      Serial.println("☀️ Hujan berhenti - menaikkan jemuran & menggulung penutup...");

      // Servo penutup: gulung kain
      servoPenutup.write(PUTAR_NAIK);
      delay(DURASI_GERAK_MS);
      servoPenutup.write(STOP);

      // Servo utama: naikkan jemuran
      servoUtama.write(PUTAR_NAIK);
      delay(DURASI_GERAK_MS);
      servoUtama.write(STOP);
    }

    wasRaining = isRaining;
  }

  Serial.print("Temp:");
  Serial.print(g_temperature);
  Serial.print(" Hum:");
  Serial.print(g_humidity);
  Serial.print(" Rain:");
  Serial.println(isRaining ? "Yes" : "No");

  delay(1000);
}
