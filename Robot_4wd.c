#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ArduinoJson.h>

// ============ НАСТРОЙКИ Wi-Fi ============
const char* ssid = "Robot_Car";
const char* password = "12345678";

// ============ ПИНЫ L298N ============
#define IN1 D1
#define IN2 D2
#define IN3 D3
#define IN4 D4

// ============ СЕРВЕР ============
ESP8266WebServer server(80);

// ============ ПЕРЕМЕННЫЕ ============
String currentCommand = "stop";
unsigned long commandTime = 0;
const unsigned long AUTO_STOP = 5000;

// ============ ПРОТОТИПЫ ФУНКЦИЙ (объявления) ============
void stopMotors();
void moveForward();
void moveBackward();
void turnLeft();
void turnRight();
void setupPins();
void handleRoot();
void handleCommand();
void handleStatus();
void handleNotFound();

// ============ HTML СТРАНИЦА ============
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ru">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>🤖 Голосовое управление роботом</title>
    <style>
        * { margin: 0; padding: 0; box-sizing: border-box; }
        body {
            font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            min-height: 100vh;
            display: flex;
            flex-direction: column;
            align-items: center;
            padding: 20px;
            color: white;
        }
        h1 { margin-bottom: 10px; text-align: center; font-size: 1.5rem; }
        .status {
            background: rgba(255,255,255,0.2);
            padding: 10px 20px;
            border-radius: 20px;
            margin-bottom: 20px;
            font-size: 0.9rem;
        }
        .mic-btn {
            width: 120px;
            height: 120px;
            border-radius: 50%;
            border: none;
            background: white;
            color: #667eea;
            font-size: 3rem;
            cursor: pointer;
            box-shadow: 0 10px 30px rgba(0,0,0,0.3);
            transition: all 0.3s;
            margin: 20px 0;
        }
        .mic-btn:active { transform: scale(0.95); }
        .mic-btn.listening {
            background: #ff4757;
            color: white;
            animation: pulse 1.5s infinite;
        }
        @keyframes pulse {
            0%, 100% { transform: scale(1); box-shadow: 0 0 0 0 rgba(255,71,87,0.7); }
            50% { transform: scale(1.05); box-shadow: 0 0 0 20px rgba(255,71,87,0); }
        }
        .commands {
            display: grid;
            grid-template-columns: repeat(2, 1fr);
            gap: 10px;
            width: 100%;
            max-width: 300px;
            margin-top: 20px;
        }
        .cmd-btn {
            padding: 15px;
            border: none;
            border-radius: 12px;
            background: rgba(255,255,255,0.9);
            color: #333;
            font-size: 1rem;
            cursor: pointer;
            transition: all 0.2s;
        }
        .cmd-btn:active { transform: scale(0.95); background: #fff; }
        .log {
            margin-top: 20px;
            padding: 15px;
            background: rgba(0,0,0,0.3);
            border-radius: 10px;
            width: 100%;
            max-width: 300px;
            min-height: 100px;
            font-family: monospace;
            font-size: 0.85rem;
            overflow-y: auto;
        }
        .hint {
            margin-top: 15px;
            text-align: center;
            opacity: 0.8;
            font-size: 0.85rem;
            line-height: 1.4;
        }
        .current-cmd {
            font-size: 2rem;
            margin: 10px 0;
            font-weight: bold;
            text-transform: uppercase;
        }
    </style>
</head>
<body>
    <h1>🤖 Голосовой робот</h1>
    <div class="status" id="status">🔌 Подключено</div>
    
    <div class="current-cmd" id="currentCmd">СТОП</div>
    
    <button class="mic-btn" id="micBtn" onclick="toggleMic()">🎤</button>
    
    <div class="commands">
    <button class="cmd-btn" onclick="sendCmd('forward')">⬆️ Вперёд</button>
        <button class="cmd-btn" onclick="sendCmd('backward')">⬇️ Назад</button>
        <button class="cmd-btn" onclick="sendCmd('left')">⬅️ Налево</button>
        <button class="cmd-btn" onclick="sendCmd('right')">➡️ Направо</button>
        <button class="cmd-btn" onclick="sendCmd('stop')" style="grid-column: span 2; background: #ff4757; color: white;">⏹️ СТОП</button>
    </div>
    
    <div class="log" id="log">Готов к работе...</div>
    
    <div class="hint">
        🎙️ Голосовые команды:<br>
        <b>"Робот вперёд"</b> — ехать вперёд<br>
        <b>"Робот назад"</b> — ехать назад<br>
        <b>"Робот налево"</b> — поворот налево<br>
        <b>"Робот направо"</b> — поворот направо<br>
        <b>"Робот стоп"</b> — остановка
    </div>

    <script>
        const micBtn = document.getElementById('micBtn');
        const log = document.getElementById('log');
        const currentCmd = document.getElementById('currentCmd');
        let recognition = null;
        let isListening = false;

        if ('webkitSpeechRecognition' in window || 'SpeechRecognition' in window) {
            const SpeechRecognition = window.SpeechRecognition || window.webkitSpeechRecognition;
            recognition = new SpeechRecognition();
            recognition.lang = 'ru-RU';
            recognition.continuous = false;
            recognition.interimResults = false;

            recognition.onstart = () => {
                isListening = true;
                micBtn.classList.add('listening');
                addLog('🎙️ Слушаю...');
            };

            recognition.onend = () => {
                isListening = false;
                micBtn.classList.remove('listening');
            };

            recognition.onresult = (event) => {
                const transcript = event.results[0][0].transcript.toLowerCase();
                addLog('🗣️ Распознано: "' + transcript + '"');
                processVoiceCommand(transcript);
            };

            recognition.onerror = (event) => {
                addLog('❌ Ошибка: ' + event.error);
            };
        } else {
            addLog('⚠️ Голосовой ввод не поддерживается');
            micBtn.style.display = 'none';
        }

        function toggleMic() {
            if (!recognition) return;
            if (isListening) {
                recognition.stop();
            } else {
                recognition.start();
            }
        }

        function processVoiceCommand(text) {
            if (text.includes('вперёд') || text.includes('вперед')) {
                sendCmd('forward');
            } else if (text.includes('назад')) {
                sendCmd('backward');
            } else if (text.includes('налево') || text.includes('лево')) {
                sendCmd('left');
            } else if (text.includes('направо') || text.includes('право')) {
                sendCmd('right');
            } else if (text.includes('стоп') || text.includes('стой') || text.includes('хватит')) {
                sendCmd('stop');
            } else {
                addLog('❓ Команда не распознана');
            }
        }

        function sendCmd(cmd) {
            fetch('/cmd?action=' + cmd)
                .then(r => r.json())
                .then(data => {
                    currentCmd.textContent = data.command.toUpperCase();
                    addLog('✅ Отправлено: ' + data.command);
                    updateStatus(data.command);
                })
                .catch(e => addLog('❌ Ошибка сети: ' + e));
        }

        function updateStatus(cmd) {
            const icons = {
                'forward': '⬆️ Вперёд',
                'backward': '⬇️ Назад',
                'left': '⬅️ Налево',
                'right': '➡️ Направо',
                'stop': '⏹️ СТОП'
            };
            document.getElementById('status').textContent = icons[cmd] || '❓ Неизвестно';
        }

        function addLog(msg) {
            const time = new Date().toLocaleTimeString('ru-RU', {hour: '2-digit', minute:'2-digit', second:'2-digit'});
            log.innerHTML = time + ' ' + msg + '<br>' + log.innerHTML;
        }

        setInterval(() => {
            fetch('/status')
                .then(r => r.json())
                .then(data => {
                    document.getElementById('status').style.opacity = '1';
                })
                .catch(() => {
                    document.getElementById('status').textContent = '🔴 Нет связи';
                    document.getElementById('status').style.opacity = '0.5';
                });
        }, 3000);
    </script>
</body>
</html>
)rawliteral";

// ============ ФУНКЦИИ ДВИЖЕНИЯ ============

void stopMotors() {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, LOW);
    Serial.println("🛑 СТОП");
}

void moveForward() {
    digitalWrite(IN1, HIGH);
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
    Serial.println("⬆️ ВПЕРЁД");
}

void moveBackward() {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, HIGH);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, HIGH);
    Serial.println("⬇️ НАЗАД");
}

void turnLeft() {
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
    Serial.println("⬅️ НАЛЕВО");
}

void turnRight() {
    digitalWrite(IN1, HIGH);
    digitalWrite(IN2, LOW);
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, LOW);
    Serial.println("➡️ НАПРАВО");
}

void setupPins() {
    pinMode(IN1, OUTPUT);
    pinMode(IN2, OUTPUT);
    pinMode(IN3, OUTPUT);
    pinMode(IN4, OUTPUT);
    stopMotors();
}

// ============ ОБРАБОТЧИКИ HTTP ============

void handleRoot() {
    server.send(200, "text/html", INDEX_HTML);
}

void handleCommand() {
    String action = server.arg("action");
    
    if (action == "forward") {
        moveForward();
        currentCommand = "forward";
    } else if (action == "backward") {
        moveBackward();
        currentCommand = "backward";
    } else if (action == "left") {
        turnLeft();
        currentCommand = "left";
    } else if (action == "right") {
        turnRight();
        currentCommand = "right";
    } else if (action == "stop") {
        stopMotors();
        currentCommand = "stop";
    } else {
        server.send(400, "application/json", "{\"error\":\"unknown command\"}");
        return;
    }
    
    commandTime = millis();
    
    StaticJsonDocument<200> doc;
    doc["command"] = currentCommand;
    doc["status"] = "ok";
    
    String output;
    serializeJson(doc, output);
    server.send(200, "application/json", output);
}

void handleStatus() {
    StaticJsonDocument<200> doc;
    doc["command"] = currentCommand;
    doc["uptime"] = millis() / 1000;
    
    String output;
    serializeJson(doc, output);
    server.send(200, "application/json", output);
}

void handleNotFound() {
    server.send(404, "text/plain", "Not Found");
}

// ============ SETUP & LOOP ============

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("\n\n🤖 РОБОТ ЗАПУСКАЕТСЯ...");
    
    setupPins();
    
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid, password);
    
    IPAddress myIP = WiFi.softAPIP();
    Serial.print("📡 Wi-Fi сеть: ");
    Serial.println(ssid);
    Serial.print("🔑 Пароль: ");
    Serial.println(password);
    Serial.print("🌐 IP адрес робота: ");
    Serial.println(myIP);
    
    server.on("/", handleRoot);
    server.on("/cmd", handleCommand);
    server.on("/status", handleStatus);
    server.onNotFound(handleNotFound);
    
    server.begin();
    Serial.println("✅ HTTP сервер запущен");
    Serial.println("📱 Подключись к Wi-Fi и открой браузер");
}

void loop() {
    server.handleClient();
    
    if (currentCommand != "stop" && millis() - commandTime > AUTO_STOP) {
        stopMotors();
        currentCommand = "stop";
        Serial.println("⏰ Автостоп по таймауту");
    }
    
    delay(1);
}
