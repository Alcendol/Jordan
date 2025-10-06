#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include "DHT11.h"

Servo servoBase;
DHT11 dht11(25);   // DHT11 connected to GPIO 25

int sensorPin = 14;   // water sensor (digital out)
int servoPin  = 2;    // servo pin
int sensorValue = 0;

// ---- sensor cache (global, updated in loop) ----
float g_temperature = NAN;
float g_humidity = NAN;

// ---- WiFi config ----
const char* ssid     = "QuasQuasWex";      
const char* password = "Hindergas"; 

WebServer server(80);

// endpoint: halaman utama (serves React app)
void handleRoot() {
  // Halaman HTML + React (CDN). Menggunakan polling fetch('/data').
  String html = R"rawliteral(
  <!DOCTYPE html>
  <html>
  <head>
    <meta charset="UTF-8" />
    <meta name="viewport" content="width=device-width,initial-scale=1">
    <title>ESP32 Sensor Dashboard (React)</title>
    <style>
      body { font-family: Arial, Helvetica, sans-serif; background:#f4f6f9; padding:20px; text-align:center; }
      .card { display:inline-block; background:white; border-radius:12px; padding:20px; margin:10px; box-shadow:0 4px 10px rgba(0,0,0,0.08); width:220px; }
      .value { font-size:28px; font-weight:700; color:#0066cc; }
      .label { font-size:14px; color:#555; margin-top:8px; }
      .status-ok { color:green; font-weight:700; }
      .status-alert { color:red; font-weight:700; }
      header { margin-bottom:18px; }
      footer { margin-top:18px; color:#999; font-size:12px; }
    </style>
    <!-- React + ReactDOM + Babel (for JSX) dari CDN -->
    <script crossorigin src="https://unpkg.com/react@18/umd/react.development.js"></script>
    <script crossorigin src="https://unpkg.com/react-dom@18/umd/react-dom.development.js"></script>
    <script src="https://unpkg.com/babel-standalone@6/babel.min.js"></script>
  </head>
  <body>
    <header>
      <h1>🌡️ ESP32 Sensor Dashboard (React)</h1>
      <div id="ip-info"></div>
    </header>

    <div id="root"></div>

    <footer>ESP32 Local Server Demo</footer>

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
        const [data, setData] = useState({temperature: null, humidity: null, sensor: null, ip: null});
        const [error, setError] = useState(null);

        // fetch data function
        async function fetchData() {
          try {
            const res = await fetch('/data', {cache: "no-store"});
            if (!res.ok) throw new Error('HTTP ' + res.status);
            const j = await res.json();
            setData({
              temperature: j.temperature,
              humidity: j.humidity,
              sensor: j.sensor,
              ip: j.ip || data.ip
            });
            setError(null);
          } catch (e) {
            setError(e.message);
          }
        }

        useEffect(() => {
          // initial fetch
          fetchData();
          // polling tiap 1000 ms (1 detik)
          const id = setInterval(fetchData, 1000);
          return () => clearInterval(id);
        }, []);

        useEffect(() => {
          // show IP info
          const el = document.getElementById('ip-info');
          if (data.ip) el.innerText = 'Device IP: ' + data.ip;
        }, [data.ip]);

        return (
          <div>
            {error && <div style={{color:'red'}}>Error: {error}</div>}
            <div>
              <Card label="Temperature" value={data.temperature===null ? '—' : data.temperature + ' °C'} />
              <Card label="Humidity" value={data.humidity===null ? '—' : data.humidity + ' %'} />
              <Card label="Water Sensor" value={data.sensor===0 ? 'DETECTED' : (data.sensor===1 ? 'NONE' : '—')} statusClass={data.sensor===0 ? 'status-alert' : 'status-ok'} />
            </div>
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

// endpoint: data JSON
void handleData() {
  // Build JSON from global cached variables
  String json = "{";
  if (!isnan(g_temperature)) {
    json += "\"temperature\": " + String(g_temperature, 2) + ",";
  } else {
    json += "\"temperature\": null,";
  }
  if (!isnan(g_humidity)) {
    json += "\"humidity\": " + String(g_humidity, 2) + ",";
  } else {
    json += "\"humidity\": null,";
  }
  json += "\"sensor\": " + String(sensorValue) + ",";
  json += "\"ip\": \"" + WiFi.localIP().toString() + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  servoBase.attach(servoPin);
  pinMode(sensorPin, INPUT);

  // ---- connect WiFi ----
  Serial.println("Connecting to WiFi...");
  WiFi.begin(ssid, password);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (millis() - start > 20000) { // timeout 20s
      Serial.println("\nFailed to connect to WiFi (timeout).");
      break;
    }
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected.");
    Serial.print("ESP32 IP Address: ");
    Serial.println(WiFi.localIP());
  }

  // route
  server.on("/", handleRoot);
  server.on("/data", HTTP_GET, handleData);

  server.begin();
}

void loop() {
  // --- read DHT11 sensor ---
  float temperature = dht11.readTemperature();
  float humidity    = dht11.readHumidity();

  // update cached globals so handler /data dapat membalas cepat
  g_temperature = temperature;
  g_humidity = humidity;

  if (!isnan(temperature) && !isnan(humidity)) {
    Serial.print("Temp: ");
    Serial.print(temperature);
    Serial.print(" °C  Hum: ");
    Serial.print(humidity);
    Serial.println(" %");
  } else {
    Serial.println("DHT11 read error");
  }

  sensorValue = digitalRead(sensorPin);
  if (sensorValue == 0){
    servoBase.write(180);
  } else {
    servoBase.write(90);
  }

  server.handleClient();

  // delay singkat untuk stabilitas loop (sensor read interval)
  delay(1000);
}
