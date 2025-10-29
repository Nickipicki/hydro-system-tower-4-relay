#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ArduinoJson.h>
#include <EEPROM.h>

// Pin definitions
#define SOIL_MOISTURE_PIN A0
#define RELAY1_PIN D1  // Pump 1
#define RELAY2_PIN D2  // Pump 2
#define RELAY3_PIN D5  // Pump 3
#define RELAY4_PIN D6  // Pump 4

// WiFi credentials
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// Web server
ESP8266WebServer server(80);

// System settings
struct SystemSettings {
  int moistureThreshold = 30;  // Percentage below which to water
  int wateringDuration = 5000; // Duration in milliseconds
  bool autoMode = true;
  int sensorReadInterval = 30000; // 30 seconds
} settings;

// System state
struct SystemState {
  int moistureLevel = 0;
  bool pump1Status = false;
  bool pump2Status = false;
  bool pump3Status = false;
  bool pump4Status = false;
  unsigned long lastWatering = 0;
  unsigned long lastSensorRead = 0;
} state;

// EEPROM addresses
#define EEPROM_SIZE 512
#define SETTINGS_ADDR 0

void setup() {
  Serial.begin(115200);
  
  // Initialize EEPROM
  EEPROM.begin(EEPROM_SIZE);
  loadSettings();
  
  // Initialize pins
  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);
  pinMode(RELAY3_PIN, OUTPUT);
  pinMode(RELAY4_PIN, OUTPUT);
  pinMode(SOIL_MOISTURE_PIN, INPUT);
  
  // Turn off all pumps initially
  digitalWrite(RELAY1_PIN, HIGH);
  digitalWrite(RELAY2_PIN, HIGH);
  digitalWrite(RELAY3_PIN, HIGH);
  digitalWrite(RELAY4_PIN, HIGH);
  
  // Connect to WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  
  Serial.println("WiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
  
  // Setup web server routes
  setupWebServer();
  
  server.begin();
  Serial.println("Web server started");
}

void loop() {
  server.handleClient();
  
  // Read soil moisture sensor periodically
  if (millis() - state.lastSensorRead > settings.sensorReadInterval) {
    readSoilMoisture();
    state.lastSensorRead = millis();
  }
  
  // Auto irrigation logic
  if (settings.autoMode && state.moistureLevel < settings.moistureThreshold) {
    if (millis() - state.lastWatering > 60000) { // Minimum 1 minute between waterings
      startWatering(1); // Water with pump 1
      state.lastWatering = millis();
    }
  }
  
  delay(100);
}

void readSoilMoisture() {
  int sensorValue = analogRead(SOIL_MOISTURE_PIN);
  // Convert to percentage (0-100%)
  // Higher values = more moisture
  state.moistureLevel = map(sensorValue, 0, 1023, 0, 100);
  Serial.print("Soil moisture: ");
  Serial.print(state.moistureLevel);
  Serial.println("%");
}

void startWatering(int pumpNumber) {
  int pumpPin;
  switch(pumpNumber) {
    case 1: pumpPin = RELAY1_PIN; state.pump1Status = true; break;
    case 2: pumpPin = RELAY2_PIN; state.pump2Status = true; break;
    case 3: pumpPin = RELAY3_PIN; state.pump3Status = true; break;
    case 4: pumpPin = RELAY4_PIN; state.pump4Status = true; break;
    default: return;
  }
  
  digitalWrite(pumpPin, LOW); // Relay is active LOW
  Serial.print("Pump ");
  Serial.print(pumpNumber);
  Serial.println(" started");
  
  delay(settings.wateringDuration);
  
  digitalWrite(pumpPin, HIGH);
  switch(pumpNumber) {
    case 1: state.pump1Status = false; break;
    case 2: state.pump2Status = false; break;
    case 3: state.pump3Status = false; break;
    case 4: state.pump4Status = false; break;
  }
  
  Serial.print("Pump ");
  Serial.print(pumpNumber);
  Serial.println(" stopped");
}

void setupWebServer() {
  // Main dashboard
  server.on("/", handleRoot);
  
  // API endpoints
  server.on("/api/status", handleStatus);
  server.on("/api/control", HTTP_POST, handleControl);
  server.on("/api/settings", HTTP_GET, handleGetSettings);
  server.on("/api/settings", HTTP_POST, handleSetSettings);
  
  // Static files
  server.on("/style.css", handleCSS);
  server.on("/script.js", handleJS);
  
  server.onNotFound(handleNotFound);
}

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Hydroponic Control System</title>
    <link rel="stylesheet" href="/style.css">
</head>
<body>
    <div class="container">
        <header>
            <h1>🌱 Hydroponic Control System</h1>
            <div class="status-indicator" id="connectionStatus">
                <span class="status-dot"></span>
                <span>Verbunden</span>
            </div>
        </header>

        <div class="dashboard">
            <!-- Soil Moisture Card -->
            <div class="card">
                <h2>🌡️ Bodenfeuchtigkeit</h2>
                <div class="moisture-display">
                    <div class="moisture-circle">
                        <span id="moistureValue">0</span>%
                    </div>
                    <div class="moisture-bar">
                        <div class="moisture-fill" id="moistureBar"></div>
                    </div>
                </div>
                <p class="moisture-status" id="moistureStatus">Messung...</p>
            </div>

            <!-- Pump Control Card -->
            <div class="card">
                <h2>💧 Pumpensteuerung</h2>
                <div class="pump-controls">
                    <div class="pump-item">
                        <label>Pumpe 1</label>
                        <button class="pump-btn" id="pump1Btn" onclick="togglePump(1)">
                            <span class="pump-icon">💧</span>
                            <span class="pump-text">AUS</span>
                        </button>
                    </div>
                    <div class="pump-item">
                        <label>Pumpe 2</label>
                        <button class="pump-btn" id="pump2Btn" onclick="togglePump(2)">
                            <span class="pump-icon">💧</span>
                            <span class="pump-text">AUS</span>
                        </button>
                    </div>
                    <div class="pump-item">
                        <label>Pumpe 3</label>
                        <button class="pump-btn" id="pump3Btn" onclick="togglePump(3)">
                            <span class="pump-icon">💧</span>
                            <span class="pump-text">AUS</span>
                        </button>
                    </div>
                    <div class="pump-item">
                        <label>Pumpe 4</label>
                        <button class="pump-btn" id="pump4Btn" onclick="togglePump(4)">
                            <span class="pump-icon">💧</span>
                            <span class="pump-text">AUS</span>
                        </button>
                    </div>
                </div>
            </div>

            <!-- Auto Mode Card -->
            <div class="card">
                <h2>🤖 Automatischer Modus</h2>
                <div class="auto-controls">
                    <label class="switch">
                        <input type="checkbox" id="autoModeToggle" onchange="toggleAutoMode()">
                        <span class="slider"></span>
                    </label>
                    <span id="autoModeStatus">Aktiviert</span>
                </div>
                <div class="settings-preview">
                    <p>Schwellenwert: <span id="thresholdValue">30</span>%</p>
                    <p>Bewässerungsdauer: <span id="durationValue">5</span>s</p>
                </div>
                <button class="settings-btn" onclick="openSettings()">⚙️ Einstellungen</button>
            </div>
        </div>

        <!-- Settings Modal -->
        <div id="settingsModal" class="modal">
            <div class="modal-content">
                <div class="modal-header">
                    <h2>⚙️ Systemeinstellungen</h2>
                    <span class="close" onclick="closeSettings()">&times;</span>
                </div>
                <div class="modal-body">
                    <div class="setting-group">
                        <label for="moistureThreshold">Feuchtigkeitsschwellenwert (%)</label>
                        <input type="range" id="moistureThreshold" min="10" max="80" value="30">
                        <span id="thresholdDisplay">30%</span>
                    </div>
                    <div class="setting-group">
                        <label for="wateringDuration">Bewässerungsdauer (Sekunden)</label>
                        <input type="range" id="wateringDuration" min="1" max="30" value="5">
                        <span id="durationDisplay">5s</span>
                    </div>
                    <div class="setting-group">
                        <label for="sensorInterval">Sensor-Intervall (Sekunden)</label>
                        <input type="range" id="sensorInterval" min="10" max="300" value="30">
                        <span id="intervalDisplay">30s</span>
                    </div>
                </div>
                <div class="modal-footer">
                    <button class="btn btn-secondary" onclick="closeSettings()">Abbrechen</button>
                    <button class="btn btn-primary" onclick="saveSettings()">Speichern</button>
                </div>
            </div>
        </div>
    </div>

    <script src="/script.js"></script>
</body>
</html>
)rawliteral";
  
  server.send(200, "text/html", html);
}

void handleStatus() {
  DynamicJsonDocument doc(1024);
  doc["moistureLevel"] = state.moistureLevel;
  doc["pump1Status"] = state.pump1Status;
  doc["pump2Status"] = state.pump2Status;
  doc["pump3Status"] = state.pump3Status;
  doc["pump4Status"] = state.pump4Status;
  doc["autoMode"] = settings.autoMode;
  doc["moistureThreshold"] = settings.moistureThreshold;
  doc["wateringDuration"] = settings.wateringDuration;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleControl() {
  if (server.hasArg("plain")) {
    DynamicJsonDocument doc(1024);
    deserializeJson(doc, server.arg("plain"));
    
    if (doc.containsKey("pump")) {
      int pumpNumber = doc["pump"];
      bool action = doc["action"];
      
      if (action) {
        startWatering(pumpNumber);
      } else {
        // Stop specific pump
        int pumpPin;
        switch(pumpNumber) {
          case 1: pumpPin = RELAY1_PIN; state.pump1Status = false; break;
          case 2: pumpPin = RELAY2_PIN; state.pump2Status = false; break;
          case 3: pumpPin = RELAY3_PIN; state.pump3Status = false; break;
          case 4: pumpPin = RELAY4_PIN; state.pump4Status = false; break;
          default: return;
        }
        digitalWrite(pumpPin, HIGH);
      }
    }
    
    if (doc.containsKey("autoMode")) {
      settings.autoMode = doc["autoMode"];
      saveSettings();
    }
  }
  
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void handleGetSettings() {
  DynamicJsonDocument doc(512);
  doc["moistureThreshold"] = settings.moistureThreshold;
  doc["wateringDuration"] = settings.wateringDuration;
  doc["autoMode"] = settings.autoMode;
  doc["sensorReadInterval"] = settings.sensorReadInterval;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleSetSettings() {
  if (server.hasArg("plain")) {
    DynamicJsonDocument doc(512);
    deserializeJson(doc, server.arg("plain"));
    
    if (doc.containsKey("moistureThreshold")) {
      settings.moistureThreshold = doc["moistureThreshold"];
    }
    if (doc.containsKey("wateringDuration")) {
      settings.wateringDuration = doc["wateringDuration"] * 1000; // Convert to milliseconds
    }
    if (doc.containsKey("sensorReadInterval")) {
      settings.sensorReadInterval = doc["sensorReadInterval"] * 1000; // Convert to milliseconds
    }
    
    saveSettings();
  }
  
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void handleCSS() {
  String css = R"rawliteral(
* {
    margin: 0;
    padding: 0;
    box-sizing: border-box;
}

body {
    font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
    background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
    min-height: 100vh;
    color: #333;
}

.container {
    max-width: 1200px;
    margin: 0 auto;
    padding: 20px;
}

header {
    background: rgba(255, 255, 255, 0.95);
    border-radius: 15px;
    padding: 20px;
    margin-bottom: 20px;
    display: flex;
    justify-content: space-between;
    align-items: center;
    box-shadow: 0 8px 32px rgba(0, 0, 0, 0.1);
}

header h1 {
    color: #2c3e50;
    font-size: 2.5rem;
    font-weight: 700;
}

.status-indicator {
    display: flex;
    align-items: center;
    gap: 10px;
    font-weight: 600;
    color: #27ae60;
}

.status-dot {
    width: 12px;
    height: 12px;
    background: #27ae60;
    border-radius: 50%;
    animation: pulse 2s infinite;
}

@keyframes pulse {
    0% { opacity: 1; }
    50% { opacity: 0.5; }
    100% { opacity: 1; }
}

.dashboard {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(350px, 1fr));
    gap: 20px;
}

.card {
    background: rgba(255, 255, 255, 0.95);
    border-radius: 15px;
    padding: 25px;
    box-shadow: 0 8px 32px rgba(0, 0, 0, 0.1);
    backdrop-filter: blur(10px);
    border: 1px solid rgba(255, 255, 255, 0.2);
}

.card h2 {
    color: #2c3e50;
    margin-bottom: 20px;
    font-size: 1.5rem;
    font-weight: 600;
}

.moisture-display {
    text-align: center;
    margin-bottom: 20px;
}

.moisture-circle {
    width: 120px;
    height: 120px;
    border-radius: 50%;
    background: linear-gradient(135deg, #74b9ff, #0984e3);
    display: flex;
    align-items: center;
    justify-content: center;
    margin: 0 auto 20px;
    color: white;
    font-size: 2rem;
    font-weight: bold;
    box-shadow: 0 4px 20px rgba(116, 185, 255, 0.3);
}

.moisture-bar {
    width: 100%;
    height: 20px;
    background: #ecf0f1;
    border-radius: 10px;
    overflow: hidden;
    margin-bottom: 10px;
}

.moisture-fill {
    height: 100%;
    background: linear-gradient(90deg, #e74c3c, #f39c12, #27ae60);
    border-radius: 10px;
    transition: width 0.5s ease;
}

.moisture-status {
    font-size: 1.1rem;
    font-weight: 600;
    color: #2c3e50;
}

.pump-controls {
    display: grid;
    grid-template-columns: repeat(2, 1fr);
    gap: 15px;
}

.pump-item {
    text-align: center;
}

.pump-item label {
    display: block;
    margin-bottom: 10px;
    font-weight: 600;
    color: #2c3e50;
}

.pump-btn {
    width: 100%;
    padding: 15px;
    border: none;
    border-radius: 10px;
    background: #ecf0f1;
    color: #2c3e50;
    font-size: 1rem;
    font-weight: 600;
    cursor: pointer;
    transition: all 0.3s ease;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 5px;
}

.pump-btn:hover {
    transform: translateY(-2px);
    box-shadow: 0 4px 15px rgba(0, 0, 0, 0.2);
}

.pump-btn.active {
    background: linear-gradient(135deg, #00b894, #00a085);
    color: white;
}

.pump-icon {
    font-size: 1.5rem;
}

.auto-controls {
    display: flex;
    align-items: center;
    gap: 15px;
    margin-bottom: 20px;
}

.switch {
    position: relative;
    display: inline-block;
    width: 60px;
    height: 34px;
}

.switch input {
    opacity: 0;
    width: 0;
    height: 0;
}

.slider {
    position: absolute;
    cursor: pointer;
    top: 0;
    left: 0;
    right: 0;
    bottom: 0;
    background-color: #ccc;
    transition: .4s;
    border-radius: 34px;
}

.slider:before {
    position: absolute;
    content: "";
    height: 26px;
    width: 26px;
    left: 4px;
    bottom: 4px;
    background-color: white;
    transition: .4s;
    border-radius: 50%;
}

input:checked + .slider {
    background-color: #2196F3;
}

input:checked + .slider:before {
    transform: translateX(26px);
}

.settings-preview {
    background: #f8f9fa;
    padding: 15px;
    border-radius: 10px;
    margin-bottom: 15px;
}

.settings-preview p {
    margin-bottom: 5px;
    color: #2c3e50;
}

.settings-btn {
    width: 100%;
    padding: 12px;
    background: linear-gradient(135deg, #6c5ce7, #a29bfe);
    color: white;
    border: none;
    border-radius: 10px;
    font-size: 1rem;
    font-weight: 600;
    cursor: pointer;
    transition: all 0.3s ease;
}

.settings-btn:hover {
    transform: translateY(-2px);
    box-shadow: 0 4px 15px rgba(108, 92, 231, 0.3);
}

.modal {
    display: none;
    position: fixed;
    z-index: 1000;
    left: 0;
    top: 0;
    width: 100%;
    height: 100%;
    background-color: rgba(0, 0, 0, 0.5);
    backdrop-filter: blur(5px);
}

.modal-content {
    background-color: white;
    margin: 5% auto;
    padding: 0;
    border-radius: 15px;
    width: 90%;
    max-width: 500px;
    box-shadow: 0 20px 60px rgba(0, 0, 0, 0.3);
    animation: modalSlideIn 0.3s ease;
}

@keyframes modalSlideIn {
    from {
        opacity: 0;
        transform: translateY(-50px);
    }
    to {
        opacity: 1;
        transform: translateY(0);
    }
}

.modal-header {
    padding: 20px 25px;
    border-bottom: 1px solid #ecf0f1;
    display: flex;
    justify-content: space-between;
    align-items: center;
}

.modal-header h2 {
    color: #2c3e50;
    margin: 0;
}

.close {
    color: #aaa;
    font-size: 28px;
    font-weight: bold;
    cursor: pointer;
    transition: color 0.3s ease;
}

.close:hover {
    color: #e74c3c;
}

.modal-body {
    padding: 25px;
}

.setting-group {
    margin-bottom: 25px;
}

.setting-group label {
    display: block;
    margin-bottom: 10px;
    font-weight: 600;
    color: #2c3e50;
}

.setting-group input[type="range"] {
    width: 100%;
    margin-bottom: 10px;
    -webkit-appearance: none;
    appearance: none;
    height: 8px;
    border-radius: 5px;
    background: #ecf0f1;
    outline: none;
}

.setting-group input[type="range"]::-webkit-slider-thumb {
    -webkit-appearance: none;
    appearance: none;
    width: 20px;
    height: 20px;
    border-radius: 50%;
    background: #3498db;
    cursor: pointer;
    box-shadow: 0 2px 6px rgba(0, 0, 0, 0.2);
}

.setting-group input[type="range"]::-moz-range-thumb {
    width: 20px;
    height: 20px;
    border-radius: 50%;
    background: #3498db;
    cursor: pointer;
    border: none;
    box-shadow: 0 2px 6px rgba(0, 0, 0, 0.2);
}

.modal-footer {
    padding: 20px 25px;
    border-top: 1px solid #ecf0f1;
    display: flex;
    gap: 15px;
    justify-content: flex-end;
}

.btn {
    padding: 12px 24px;
    border: none;
    border-radius: 8px;
    font-size: 1rem;
    font-weight: 600;
    cursor: pointer;
    transition: all 0.3s ease;
}

.btn-primary {
    background: linear-gradient(135deg, #3498db, #2980b9);
    color: white;
}

.btn-primary:hover {
    transform: translateY(-2px);
    box-shadow: 0 4px 15px rgba(52, 152, 219, 0.3);
}

.btn-secondary {
    background: #ecf0f1;
    color: #2c3e50;
}

.btn-secondary:hover {
    background: #d5dbdb;
}

@media (max-width: 768px) {
    .container {
        padding: 10px;
    }
    
    header h1 {
        font-size: 2rem;
    }
    
    .dashboard {
        grid-template-columns: 1fr;
    }
    
    .pump-controls {
        grid-template-columns: 1fr;
    }
    
    .modal-content {
        margin: 10% auto;
        width: 95%;
    }
}
)rawliteral";
  
  server.send(200, "text/css", css);
}

void handleJS() {
  String js = R"rawliteral(
let isUpdating = false;

// Initialize the application
document.addEventListener('DOMContentLoaded', function() {
    updateStatus();
    setInterval(updateStatus, 2000); // Update every 2 seconds
    
    // Setup range sliders
    setupRangeSliders();
});

function setupRangeSliders() {
    const sliders = ['moistureThreshold', 'wateringDuration', 'sensorInterval'];
    
    sliders.forEach(sliderId => {
        const slider = document.getElementById(sliderId);
        const display = document.getElementById(sliderId.replace('Threshold', 'Display').replace('Duration', 'Display').replace('Interval', 'Display'));
        
        if (slider && display) {
            slider.addEventListener('input', function() {
                if (sliderId === 'moistureThreshold') {
                    display.textContent = this.value + '%';
                } else if (sliderId === 'wateringDuration') {
                    display.textContent = this.value + 's';
                } else if (sliderId === 'sensorInterval') {
                    display.textContent = this.value + 's';
                }
            });
        }
    });
}

async function updateStatus() {
    if (isUpdating) return;
    isUpdating = true;
    
    try {
        const response = await fetch('/api/status');
        const data = await response.json();
        
        // Update moisture display
        document.getElementById('moistureValue').textContent = data.moistureLevel;
        const moistureBar = document.getElementById('moistureBar');
        moistureBar.style.width = data.moistureLevel + '%';
        
        // Update moisture status text
        const moistureStatus = document.getElementById('moistureStatus');
        if (data.moistureLevel < 20) {
            moistureStatus.textContent = 'Sehr trocken - Bewässerung erforderlich';
            moistureStatus.style.color = '#e74c3c';
        } else if (data.moistureLevel < 40) {
            moistureStatus.textContent = 'Trocken - Bald bewässern';
            moistureStatus.style.color = '#f39c12';
        } else if (data.moistureLevel < 70) {
            moistureStatus.textContent = 'Optimal - Gute Feuchtigkeit';
            moistureStatus.style.color = '#27ae60';
        } else {
            moistureStatus.textContent = 'Sehr feucht - Keine Bewässerung nötig';
            moistureStatus.style.color = '#3498db';
        }
        
        // Update pump buttons
        updatePumpButton(1, data.pump1Status);
        updatePumpButton(2, data.pump2Status);
        updatePumpButton(3, data.pump3Status);
        updatePumpButton(4, data.pump4Status);
        
        // Update auto mode
        const autoToggle = document.getElementById('autoModeToggle');
        const autoStatus = document.getElementById('autoModeStatus');
        autoToggle.checked = data.autoMode;
        autoStatus.textContent = data.autoMode ? 'Aktiviert' : 'Deaktiviert';
        
        // Update settings display
        document.getElementById('thresholdValue').textContent = data.moistureThreshold;
        document.getElementById('durationValue').textContent = data.wateringDuration / 1000;
        
    } catch (error) {
        console.error('Error updating status:', error);
        document.getElementById('connectionStatus').innerHTML = 
            '<span class="status-dot" style="background: #e74c3c;"></span><span>Verbindungsfehler</span>';
    } finally {
        isUpdating = false;
    }
}

function updatePumpButton(pumpNumber, isActive) {
    const button = document.getElementById(`pump${pumpNumber}Btn`);
    const text = button.querySelector('.pump-text');
    
    if (isActive) {
        button.classList.add('active');
        text.textContent = 'AN';
    } else {
        button.classList.remove('active');
        text.textContent = 'AUS';
    }
}

async function togglePump(pumpNumber) {
    const button = document.getElementById(`pump${pumpNumber}Btn`);
    const isCurrentlyActive = button.classList.contains('active');
    
    try {
        const response = await fetch('/api/control', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json',
            },
            body: JSON.stringify({
                pump: pumpNumber,
                action: !isCurrentlyActive
            })
        });
        
        if (response.ok) {
            updateStatus(); // Refresh status
        }
    } catch (error) {
        console.error('Error controlling pump:', error);
        alert('Fehler beim Steuern der Pumpe');
    }
}

async function toggleAutoMode() {
    const autoToggle = document.getElementById('autoModeToggle');
    
    try {
        const response = await fetch('/api/control', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json',
            },
            body: JSON.stringify({
                autoMode: autoToggle.checked
            })
        });
        
        if (response.ok) {
            updateStatus(); // Refresh status
        }
    } catch (error) {
        console.error('Error toggling auto mode:', error);
        alert('Fehler beim Ändern des Automatikmodus');
    }
}

function openSettings() {
    // Load current settings
    loadSettings();
    document.getElementById('settingsModal').style.display = 'block';
}

function closeSettings() {
    document.getElementById('settingsModal').style.display = 'none';
}

async function loadSettings() {
    try {
        const response = await fetch('/api/settings');
        const data = await response.json();
        
        document.getElementById('moistureThreshold').value = data.moistureThreshold;
        document.getElementById('wateringDuration').value = data.wateringDuration / 1000;
        document.getElementById('sensorInterval').value = data.sensorReadInterval / 1000;
        
        // Update displays
        document.getElementById('thresholdDisplay').textContent = data.moistureThreshold + '%';
        document.getElementById('durationDisplay').textContent = (data.wateringDuration / 1000) + 's';
        document.getElementById('intervalDisplay').textContent = (data.sensorReadInterval / 1000) + 's';
        
    } catch (error) {
        console.error('Error loading settings:', error);
    }
}

async function saveSettings() {
    const settings = {
        moistureThreshold: parseInt(document.getElementById('moistureThreshold').value),
        wateringDuration: parseInt(document.getElementById('wateringDuration').value),
        sensorReadInterval: parseInt(document.getElementById('sensorInterval').value)
    };
    
    try {
        const response = await fetch('/api/settings', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json',
            },
            body: JSON.stringify(settings)
        });
        
        if (response.ok) {
            closeSettings();
            updateStatus(); // Refresh status
            alert('Einstellungen gespeichert!');
        } else {
            alert('Fehler beim Speichern der Einstellungen');
        }
    } catch (error) {
        console.error('Error saving settings:', error);
        alert('Fehler beim Speichern der Einstellungen');
    }
}

// Close modal when clicking outside
window.onclick = function(event) {
    const modal = document.getElementById('settingsModal');
    if (event.target === modal) {
        closeSettings();
    }
}
)rawliteral";
  
  server.send(200, "application/javascript", js);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

void loadSettings() {
  EEPROM.get(SETTINGS_ADDR, settings);
  if (settings.moistureThreshold == 0) {
    // Default settings if EEPROM is empty
    settings.moistureThreshold = 30;
    settings.wateringDuration = 5000;
    settings.autoMode = true;
    settings.sensorReadInterval = 30000;
    saveSettings();
  }
}

void saveSettings() {
  EEPROM.put(SETTINGS_ADDR, settings);
  EEPROM.commit();
}
