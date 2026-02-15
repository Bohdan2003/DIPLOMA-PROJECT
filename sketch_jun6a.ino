#include <Arduino.h>
#include <driver/ledc.h>
#include <WiFi.h>
#include <WebSocketsServer.h>
#include <ESPAsyncWebServer.h>

volatile bool stopRequested = false;

const char* ssid = "ESP32_AP";
const char* password = "1952";

WebSocketsServer webSocket = WebSocketsServer(81);
AsyncWebServer server(80);

const int ENGINE_FORWARD_X = 21;
const int ENGINE_BACK_X = 12;
const int ENGINE_FORWARD_Y = 22;
const int ENGINE_BACK_Y = 23;
const int ENGINE_FORWARD_Z = 18;
const int ENGINE_BACK_Z = 19;

const byte SENSOR_PIN_X = 15;
const byte SENSOR_PIN_Y = 5;

volatile int enginePositionX = 0;
volatile int enginePositionY = 0;
volatile int engineDirectionX = 1;
volatile int engineDirectionY = 1;

void IRAM_ATTR onObstacleDetectedX() {
  enginePositionX += engineDirectionX;
}

void IRAM_ATTR onObstacleDetectedY() {
  enginePositionY += engineDirectionY;
}

void setup() {
  Serial.begin(115200);
  
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);
  delay(1000);
  Serial.println("Точка доступа запущена");
  Serial.print("IP адрес: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/html", R"rawliteral(
      <!DOCTYPE html>
      <html>
      <head>
        <title>ESP32 Control</title>
        <style>
          button {
            width: 100%;
            display: block;
            height: 300px;
            border-radius: 8px;
            padding: 20px;
            user-select: none;
            background-color: #4CAF50;
            color: white;
            font-size: 24px;
            border: none;
            cursor: pointer;
            transition: background-color 0.3s;
          }

          .table1 td{
            width: 19vw;
          }

          .table2 td{
            width: 32vw;
          }

          table {
            margin-bottom:120px;
          }
        </style>
      </head>
      <body>
        <table class="table1">
          <tbody>
            <tr>
              <td></td>
              <td><button>ahead</button></td>
              <td></td>
              <td></td>
              <td><button>up</button></td>
            </tr> 
            <tr>
              <td><button>left</button></td>
              <td></td>
              <td><button>right</button></td>
              <td></td>
              <td></td>
            </tr>
            <tr>
              <td></td>
              <td><button>back</button></td>
              <td></td>
              <td></td>
              <td><button>down</button></td>
            </tr>     
          </tbody>
        </table>
        <table class="table2">
          <tbody>
            <tr>
              <td><button data-posX="10" data-posY="60"></button></td>
              <td><button data-posX="20" data-posY="60"></button></td>
              <td><button data-posX="30" data-posY="60"></button></td>
            </tr>
            <tr>
              <td><button data-posX="10" data-posY="45"></button></td>
              <td><button data-posX="20" data-posY="45"></button></td>
              <td><button data-posX="30" data-posY="45"></button></td>
            </tr>
            <tr>
              <td><button data-posX="10" data-posY="30"></button></td>
              <td><button data-posX="20" data-posY="30"></button></td>
              <td><button data-posX="30" data-posY="30"></button></td>
            </tr>
             <tr>
              <td><button data-posX="10" data-posY="15"></button></td>
              <td><button data-posX="20" data-posY="15"></button></td>
              <td><button data-posX="30" data-posY="15"></button></td>
            </tr>
          </tbody>
        </table>
        <script>
          document.addEventListener('DOMContentLoaded', () => {
            if(prompt("Enter password:") === "1952") {
              var socket = new WebSocket('ws://' + location.host + ':81/');
              let message = "";
          
              socket.onopen = () => {
                console.log("Connection made");
                socket.send("stop");
              };
          
              socket.onmessage = (event) => {
                console.log("Message from server:", event.data);
              };
          
              socket.onclose = () => {
                alert("Connection close");
              };
          
              function sendMessage(mes) {
                if (socket.readyState === WebSocket.OPEN) {
                  socket.send(mes);
                  console.log(mes);
                }
              }
          
              function checkButton(e, callback, text){
                if(e.target.nodeName === "BUTTON") callback(text || e.target.textContent);
              }
          
              let table1 = document.querySelector('.table1');
              let table2 = document.querySelector('.table2');
          
              table1.addEventListener('touchstart', e => checkButton(e, sendMessage));
              table1.addEventListener('touchend', e => checkButton(e, sendMessage, "stop"));
              table1.addEventListener('touchcancel', e => checkButton(e, sendMessage, "stop"));

              table2.addEventListener('click', e => {
                console.log(e.target, e.target.dataset);
                console.log(e.target.dataset.posx, e.target.dataset.posy);
                if (e.target.dataset.posx && e.target.dataset.posy) {
                  sendMessage("setPosition " + e.target.dataset.posx + " " + e.target.dataset.posy);
                }
              });
            }
          });
        </script>
      </body>
      </html>
    )rawliteral");
  });

  server.begin();
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);

  ledcSetup(0, 5000, 8);
  ledcSetup(1, 5000, 8);
  ledcSetup(2, 5000, 8);
  ledcSetup(3, 5000, 8);
  ledcSetup(4, 5000, 8);
  ledcSetup(5, 5000, 8);

  ledcAttachPin(ENGINE_FORWARD_X, 0);
  ledcAttachPin(ENGINE_BACK_X, 1);
  ledcAttachPin(ENGINE_FORWARD_Y, 2);
  ledcAttachPin(ENGINE_BACK_Y, 3);
  ledcAttachPin(ENGINE_FORWARD_Z, 4);
  ledcAttachPin(ENGINE_BACK_Z, 5);

  pinMode(SENSOR_PIN_X, INPUT);
  pinMode(SENSOR_PIN_Y, INPUT);
  attachInterrupt(digitalPinToInterrupt(SENSOR_PIN_X), onObstacleDetectedX, FALLING);
  attachInterrupt(digitalPinToInterrupt(SENSOR_PIN_Y), onObstacleDetectedY, FALLING);
}

void handleEngine(String command, int speed = 255) {
  if (command == "left") {
    engineDirectionX = -1;
    setEngineSpeed(0, 1, -speed);
  } else if (command == "right") {
    engineDirectionX = 1;
    setEngineSpeed(0, 1, speed);
  } else if (command == "ahead") {
    engineDirectionY = -1;
    setEngineSpeed(2, 3, speed);
  } else if (command == "back") {
    engineDirectionY = 1;
    setEngineSpeed(2, 3, -speed);
  } if (command == "up") {
    setEngineSpeed(4, 5, speed);
  } if (command == "down") {
    setEngineSpeed(4, 5, -speed);
  } if (command == "stop") {
    Serial.println("Команда доставлена");
    setEngineSpeed(0, 1, 0);
    setEngineSpeed(2, 3, 0);
    setEngineSpeed(4, 5, 0);
  }
}

void moveToPosition(volatile int& currentPos, int targetPos, volatile int& direction, int motorA, int motorB) {
  if (targetPos < 0 || targetPos > 300 || abs(targetPos - currentPos) <= 4) return;

  direction = (targetPos < currentPos) ? -1 : 1;
  int speed = (direction == 1) ? 255 : -255;

  setEngineSpeed(motorA, motorB, speed);

  while ((direction == -1 && currentPos > targetPos) || 
         (direction == 1 && currentPos < targetPos)) {
    Serial.print("Текущая позиция: ");
    Serial.println(currentPos);
    delay(100);
  }

  setEngineSpeed(motorA, motorB, 0);
  Serial.println("Движение завершено!");
}


void setEnginePosition(int posX = -100, int posY = -100) {
  moveToPosition(enginePositionX, posX, engineDirectionX, 0, 1);
  moveToPosition(enginePositionY, posY, engineDirectionY, 2, 3);
}


void setEngineSpeed(int forwardChannel, int backwardChannel, int speed) {
  if (speed > 0) {
    ledcWrite(forwardChannel, speed);
    ledcWrite(backwardChannel, 0);
  } else if (speed < 0) {
    ledcWrite(forwardChannel, 0);
    ledcWrite(backwardChannel, -speed);
  } else {
    ledcWrite(forwardChannel, 0);
    ledcWrite(backwardChannel, 0);
  }
}

void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_TEXT) {
    String command = String((char*)payload);
    Serial.println("Команда получена: " + command);

    if (command.startsWith("setPosition")) {
      int posX, posY;

      if (sscanf(command.c_str(), "setPosition %d %d", &posX, &posY) == 2) {
          Serial.print("Перемещение в позицию: ");
          Serial.print(posX);
          Serial.print(", ");
          Serial.println(posY);

          Serial.print("Текущая позиция: ");
          Serial.print(enginePositionX);
          Serial.print(", ");
          Serial.println(enginePositionY);
          setEnginePosition(posX, posY);
      } else {
          printf("Ошибка парсинга данных\n");
      }
    } else {
      handleEngine(command);
    }
  }
}

void loop() {
  webSocket.loop();
} 
