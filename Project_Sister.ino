#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include "DHT11.h"

// ====== CONFIG PIN ======
const int servoPinUtama = 2;      // Servo utama (naik/turun jemuran)
const int servoPinPenutup = 4;    // Servo penutup kain
const int sensorHujanPin = 14;    // Sensor hujan (digital output)
const int dhtPin = 25;            // DHT11 pin

// ====== OBJECTS ======
Servo servoUtama;
Servo servoPenutup;
DHT11 dht11(dhtPin);
WebServer server(80);

// ====== WIFI CONFIG ======
const char* ssid     = "QuasQuasWex";
const char* password = "Hindergas";

// ====== STATE ======
bool isRaining = false;
bool wasRaining = false;
float g_temperature = NAN;
float g_humidity = NAN;
 

// ====== SERVO POSITIONS (0–180°) ======
const int ANGLE_JEMURAN_NAIK = 110;
const int ANGLE_JEMURAN_TURUN = 5;
const int SERVO_STOP = 90;       // untuk servo 360°
const int SERVO_CW = 180;        // searah jarum jam
const int SERVO_CCW = 0;         // berlawanan arah jarum jam
int currentJemuranAngle = 0;

// ====== INTERVAL & TIMER ======
unsigned long lastActionTime = 0;
const unsigned long intervalMinutes = 1 * 60 * 1000; // 3 menit
const int servoRunTime = 3500; // waktu servo 360° berputar untuk 720 derajat (2 detik)
// endpoint: additional control for switch

void moveServoSlow(Servo &servo, int fromAngle, int toAngle, int stepDelay = 25, int stepSize = 2) {
  if (fromAngle < toAngle) {
    for (int angle = fromAngle; angle <= toAngle; angle += stepSize) {
      servo.write(angle);
      delay(stepDelay);
    }
  } else {
    for (int angle = fromAngle; angle >= toAngle; angle -= stepSize) {
      servo.write(angle);
      delay(stepDelay);
    }
  }
  // Pastikan servo berhenti tepat di target
  servo.write(toAngle);
}

void handleSwitch() {
  if (server.method() == HTTP_POST) {
    String state = server.arg("state");
    if (state == "open") {
      servoPenutup.write(SERVO_CCW);
      delay(servoRunTime);
      servoPenutup.write(SERVO_STOP);
      delay(1500);
      moveServoSlow(servoUtama, currentJemuranAngle, ANGLE_JEMURAN_NAIK);
      currentJemuranAngle = ANGLE_JEMURAN_NAIK; 
      server.send(200, "text/plain", "Open");
    } else if (state == "close") {
      moveServoSlow(servoUtama, currentJemuranAngle, ANGLE_JEMURAN_TURUN);
      currentJemuranAngle = ANGLE_JEMURAN_TURUN;
      delay(1500);
      // servo continuous berputar 720 derajat
      servoPenutup.write(SERVO_CW);
      delay(servoRunTime);
      servoPenutup.write(SERVO_STOP);      
      server.send(200, "text/plain", "Close");
    } else {
      server.send(400, "text/plain", "Invalid state");
    }
  } else {
    server.send(405, "text/plain", "Method Not Allowed");
  }
}



// ====== WEB PAGE ======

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
      @import url('https://fonts.googleapis.com/css2?family=Orbitron:wght@400;500;700&family=Roboto:wght@300;400;700&display=swap');
      
      body { 
        font-family: 'Roboto', sans-serif; 
        background: linear-gradient(135deg, #1a1a2e 0%, #16213e 100%);
        color: #e6e6e6;
        padding: 20px; 
        text-align: center;
        margin: 0;
      }
      
      .dashboard {
        max-width: 1000px;
        margin: 0 auto;
      }
      
      .card { 
        display: inline-block; 
        background: rgba(30, 41, 59, 0.8);
        border-radius: 16px; 
        padding: 24px; 
        margin: 15px; 
        box-shadow: 0 8px 32px rgba(0, 0, 0, 0.3);
        width: 220px;
        border: 1px solid rgba(255, 255, 255, 0.1);
        backdrop-filter: blur(10px);
        transition: transform 0.3s, box-shadow 0.3s;
      }
      
      .card:hover {
        transform: translateY(-5px);
        box-shadow: 0 12px 48px rgba(0, 0, 0, 0.4);
      }
      
      .value { 
        font-size: 32px; 
        font-weight: 700;
        font-family: 'Orbitron', sans-serif;
        color: #00ccff; 
        text-shadow: 0 0 10px rgba(0, 204, 255, 0.5);
      }
      
      .label { 
        font-size: 14px; 
        color: #b3b3b3; 
        margin-top: 8px;
        text-transform: uppercase;
        letter-spacing: 1px;
      }
      
      .status-ok { 
        color: #00ff88;
        text-shadow: 0 0 10px rgba(0, 255, 136, 0.5);
      }
      
      .status-alert { 
        color: #ff3366;
        text-shadow: 0 0 10px rgba(255, 51, 102, 0.5);
      }
      
      header { 
        margin-bottom: 32px;
        padding-bottom: 20px;
        border-bottom: 1px solid rgba(255, 255, 255, 0.1);
      }
      
      h1 {
        font-family: 'Orbitron', sans-serif;
        font-size: 2.5em;
        margin: 0;
        background: linear-gradient(90deg, #00ccff, #00ff88);
        -webkit-background-clip: text;
        -webkit-text-fill-color: transparent;
        text-shadow: 0 0 20px rgba(0, 204, 255, 0.3);
      }
      
      footer { 
        margin-top: 32px; 
        color: #666; 
        font-size: 12px;
        padding-top: 20px;
        border-top: 1px solid rgba(255, 255, 255, 0.1);
      }
      
      #ip-info {
        font-family: 'Orbitron', sans-serif;
        color: #888;
        margin-top: 8px;
      }
      
      /* Switch styles */
      .switch-container {
        display: inline-block;
        background: rgba(30, 41, 59, 0.8);
        border-radius: 16px;
        padding: 24px;
        margin: 15px;
        box-shadow: 0 8px 32px rgba(0, 0, 0, 0.3);
        width: 220px;
        text-align: center;
        border: 1px solid rgba(255, 255, 255, 0.1);
        backdrop-filter: blur(10px);
      }
      
      .switch-title {
        font-family: 'Orbitron', sans-serif;
        font-size: 18px;
        margin-bottom: 20px;
        color: #00ccff;
      }
      
      .switch-btn {
        display: inline-block;
        width: 160px;
        height: 50px;
        padding: 12px;
        border: none;
        border-radius: 30px;
        font-family: 'Orbitron', sans-serif;
        font-size: 18px;
        font-weight: 700;
        cursor: pointer;
        transition: all 0.3s ease;
        box-shadow: 0 5px 15px rgba(0, 0, 0, 0.3);
        position: relative;
        overflow: hidden;
      }
      
      .switch-btn.open {
        background: linear-gradient(135deg, #00cc66, #00ff88);
        color: #003311;
      }
      
      .switch-btn.close {
        background: linear-gradient(135deg, #cc0033, #ff3366);
        color: #330011;
      }
      
      .switch-btn:before {
        content: '';
        position: absolute;
        top: 0;
        left: -100%;
        width: 100%;
        height: 100%;
        background: rgba(255, 255, 255, 0.2);
        transition: all 0.3s ease;
        transform: skewX(-30deg);
      }
      
      .switch-btn:hover:before {
        left: 100%;
      }
      
      .switch-status {
        font-family: 'Orbitron', sans-serif;
        margin-top: 16px;
        font-size: 14px;
        color: #b3b3b3;
      }
      
      .pulsating-dot {
        display: inline-block;
        width: 12px;
        height: 12px;
        border-radius: 50%;
        margin-left: 8px;
        animation: pulse 2s infinite;
      }
      
      .open-dot {
        background-color: #00ff88;
        box-shadow: 0 0 10px #00ff88;
      }
      
      .close-dot {
        background-color: #ff3366;
        box-shadow: 0 0 10px #ff3366;
      }
      
      @keyframes pulse {
        0% { transform: scale(0.8); opacity: 0.7; }
        50% { transform: scale(1.2); opacity: 1; }
        100% { transform: scale(0.8); opacity: 0.7; }
      }
    </style>
    <!-- React + ReactDOM + Babel (for JSX) dari CDN -->
    <script crossorigin src="https://unpkg.com/react@18/umd/react.development.js"></script>
    <script crossorigin src="https://unpkg.com/react-dom@18/umd/react-dom.development.js"></script>
    <script src="https://unpkg.com/babel-standalone@6/babel.min.js"></script>
  </head>
  <body>
    <header>
      <h1>🌡 ESP32 DASHBOARD</h1>
      <div id="ip-info"></div>
    </header>

    <div id="root"></div>

    <footer>ESP32 Control System</footer>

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
      
      function Switch() {
        const [switchState, setSwitchState] = useState('close');
        const [isLoading, setIsLoading] = useState(false);

        async function toggleSwitch() {
          try {
            setIsLoading(true);
            const newState = switchState === 'open' ? 'close' : 'open';

            const body = 'state=' + encodeURIComponent(newState);
            const response = await fetch('/switch', {
              method: 'POST',
              headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
              body: body
            });

            if (response.ok) setSwitchState(newState);
            else console.error('Failed to toggle switch, status', response.status);
          } catch (err) {
            console.error('Error toggling switch:', err);
          } finally {
            setIsLoading(false);
          }
        }

        return (
          <div className="switch-container">
            <div className="switch-title">CONTROL PANEL</div>
            <button
              className={'switch-btn ' + switchState}
              onClick={toggleSwitch}
              disabled={isLoading}
            >
              {switchState.toUpperCase()}
            </button>
            <div className="switch-status">
              STATUS: {switchState.toUpperCase()}
              <span className={'pulsating-dot ' + (switchState === 'open' ? 'open-dot' : 'close-dot')}></span>
            </div>
          </div>
        );
      }

      function App() {
        const [data, setData] = useState({temperature: null, humidity: null, rain: null, ip: null});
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
              rain: j.rain,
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
          if (data.ip) el.innerText = 'SYSTEM IP: ' + data.ip;
        }, [data.ip]);

        return (
          <div className="dashboard">
            {error && <div style={{color:'#ff3366', margin:'15px'}}>ERROR: {error}</div>}
            <div>
              <Card label="TEMPERATURE" value={data.temperature===null ? '—' : data.temperature + ' °C'} />
              <Card label="HUMIDITY" value={data.humidity===null ? '—' : data.humidity + ' %'} />
              <Card label="WATER SENSOR" value={data.rain===0 ? 'DETECTED' : (data.rain===1 ? 'NONE' : '—')} statusClass={data.rain===0 ? 'status-alert' : 'status-ok'} />
              <Switch />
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
  float safeTemp = isnan(g_temperature) ? 0.0 : g_temperature;
  float safeHum  = isnan(g_humidity)  ? 0.0 : g_humidity;

  // Note: rain -> 0 (detected) or 1 (none)
  int rainVal = isRaining ? 0 : 1;

  String json = "{";
  json += "\"temperature\":" + String(safeTemp, 2) + ",";
  json += "\"humidity\":"  + String(safeHum, 2)  + ",";
  json += "\"rain\":"      + String(rainVal)    + ",";
  json += "\"ip\":\""      + WiFi.localIP().toString() + "\"";
  json += "}";

  // allow the page to fetch from same origin (not strictly necessary if same origin,
  // but safe if you later test from another host)
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);

  // debug print so you can see JSON in Serial Monitor
  Serial.println("-> /data JSON: " + json);
}



// ====== SETUP ======
void setup() {
  Serial.begin(115200);

  pinMode(sensorHujanPin, INPUT);
  servoUtama.attach(servoPinUtama, 500, 2500);
  servoPenutup.attach(servoPinPenutup, 500, 2500);

  // WiFi connection
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected to WiFi!");
  Serial.println(WiFi.localIP());

  // Web routes
  server.on("/", handleRoot);
  server.on("/data", HTTP_GET, handleData);
  server.on("/switch", HTTP_POST, handleSwitch);
  server.begin();

  // Posisi awal (jemuran naik, penutup tergulung)
  servoPenutup.write(SERVO_CCW);
  delay(servoRunTime);
  servoPenutup.write(SERVO_STOP);
  moveServoSlow(servoUtama, currentJemuranAngle, ANGLE_JEMURAN_NAIK); // pastikan mulai dari posisi awal
  currentJemuranAngle = ANGLE_JEMURAN_NAIK;
}


// ====== LOOP ======
void loop() {
  server.handleClient();

  g_temperature = dht11.readTemperature();
  g_humidity = dht11.readHumidity();
  int rainValue = digitalRead(sensorHujanPin);
  isRaining = (rainValue == LOW);

  // ====== LOGIKA HUJAN ======
  if (isRaining != wasRaining) {
    if (isRaining) {
      Serial.println("🌧 Hujan terdeteksi - turunkan jemuran & buka penutup");
      moveServoSlow(servoUtama, currentJemuranAngle, ANGLE_JEMURAN_TURUN);
      currentJemuranAngle = ANGLE_JEMURAN_TURUN;
      delay(1500);
      // servo continuous berputar 720 derajat
      servoPenutup.write(SERVO_CW);
      delay(servoRunTime);
      servoPenutup.write(SERVO_STOP);
    } else {
      Serial.println("☀ Hujan berhenti - naikkan jemuran & gulung penutup");
      // gulung kembali
      servoPenutup.write(SERVO_CCW);
      delay(servoRunTime);
      servoPenutup.write(SERVO_STOP);
      delay(1500);
      moveServoSlow(servoUtama, currentJemuranAngle, ANGLE_JEMURAN_NAIK);
      currentJemuranAngle = ANGLE_JEMURAN_NAIK;
    }
    wasRaining = isRaining;
  }

  // ====== LOGIKA INTERVAL PER BEBERAPA MENIT ======
  unsigned long currentMillis = millis();
  if (!wasRaining) {
    if (currentMillis - lastActionTime >= intervalMinutes) {
      lastActionTime = currentMillis; // Reset timer

      Serial.println("⏳ Interval check: turunkan jemuran & baca suhu...");

      // Turunkan jemuran
      moveServoSlow(servoUtama, currentJemuranAngle, ANGLE_JEMURAN_TURUN);
      currentJemuranAngle = ANGLE_JEMURAN_TURUN;
      delay(5000); // tunggu beberapa detik sebelum baca suhu
      delay(2000); // Tunggu sampai stabil

      // Baca suhu setelah jemuran turun
      g_temperature = dht11.readTemperature();
      Serial.print("🌡 Suhu sekarang: ");
      Serial.println(g_temperature);

      if (g_temperature >= 32.0) {
        Serial.println("🔥 Suhu tinggi, naikkan jemuran & tutup penutup.");
        moveServoSlow(servoUtama, currentJemuranAngle, ANGLE_JEMURAN_NAIK);
        currentJemuranAngle = ANGLE_JEMURAN_NAIK;
      } else {
        Serial.println("❄ Suhu rendah, buka penutup & biarkan jemuran turun.");
        servoPenutup.write(SERVO_CW);
        delay(servoRunTime);
        servoPenutup.write(SERVO_STOP);
        // Jemuran tetap di posisi turun
      }
    }
  } else {
    // Opsional: Reset timer saat hujan, agar hitungan 3 menit dimulai ulang setelah hujan berhenti
    // Ini mencegah eksekusi langsung setelah hujan reda
    lastActionTime = currentMillis;
  }

  // ====== DEBUG ======
  Serial.print("Temp: ");
  Serial.print(g_temperature);
  Serial.print(" °C | Humidity: ");
  Serial.print(g_humidity);
  Serial.print("% | Rain: ");
  Serial.println(isRaining ? "Yes" : "No");

  delay(1000);
}