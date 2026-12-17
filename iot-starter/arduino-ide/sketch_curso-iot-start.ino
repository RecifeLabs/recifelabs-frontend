#include <WiFi.h>
#include <PubSubClient.h> // Instale via Library Manager: "PubSubClient" de Nick O'Leary

// --- CONFIGURACOES DE REDE E BROKER ---
const char* WIFI_SSID     = "SSID";
const char* WIFI_PASSWORD = "WIFIPASS";

const char* MQTT_BROKER   = "broker.emqx.io";
const int   MQTT_PORT     = 1883;
const char* MQTT_TOPIC    = "recifelabs/iot/esp32/led";
const char* MQTT_STATUS_TOPIC_BASE = "recifelabs/iot/esp32/status/";
const unsigned long HEARTBEAT_INTERVAL = 5000;

// Pino D2 (GPIO 2) - LED interno da placa ESP32
const int LED_PIN = 2;
// Ajuste o pino ou o nivel ativo conforme o modulo de rele utilizado.
const int RELAY_PIN = 4;
const int RELAY_ON_LEVEL = LOW;
const int RELAY_OFF_LEVEL = HIGH;

WiFiClient espClient;
PubSubClient client(espClient);
String deviceId;
String statusTopic;
unsigned long lastHeartbeat = 0;

void publishPresence(const char* status, bool retained) {
  String payload = "{\"deviceId\":\"" + deviceId + "\",\"status\":\"" + status +
                   ",\"timestamp\":" + String(millis()) + "}";
  client.publish(statusTopic.c_str(), payload.c_str(), retained);
}

// Conecta ao Wi-Fi
void setupWiFi() {
  delay(10);
  Serial.println();
  Serial.print("Conectando ao Wi-Fi: ");
  Serial.println(WIFI_SSID);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWi-Fi conectado! IP: ");
  Serial.println(WiFi.localIP());
}

void ensureWiFiConnected() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.println("Wi-Fi desconectado! Reconectando...");
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi reconectado! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nFalha ao reconectar Wi-Fi.");
  }
}

// Funcao executada automaticamente sempre que chega uma mensagem MQTT
void callback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  Serial.print("Mensagem recebida [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(message);

  // Aplica somente as saidas presentes no comando MQTT.
  if (message.indexOf("\"led\":\"ON\"") >= 0) {
    digitalWrite(LED_PIN, HIGH);
    Serial.println("-> LED D2 LIGADO");
  } else if (message.indexOf("\"led\":\"OFF\"") >= 0) {
    digitalWrite(LED_PIN, LOW);
    Serial.println("-> LED D2 DESLIGADO");
  }

  if (message.indexOf("\"relay\":\"ON\"") >= 0) {
    digitalWrite(RELAY_PIN, RELAY_ON_LEVEL);
    Serial.println("-> RELE LIGADO");
  } else if (message.indexOf("\"relay\":\"OFF\"") >= 0) {
    digitalWrite(RELAY_PIN, RELAY_OFF_LEVEL);
    Serial.println("-> RELE DESLIGADO");
  }
}

// Reconecta ao Broker MQTT caso a conexao caia
void reconnectMQTT() {
  while (!client.connected()) {
    if (WiFi.status() != WL_CONNECTED) {
      ensureWiFiConnected();
      if (WiFi.status() != WL_CONNECTED) {
        delay(3000);
        continue;
      }
    }

    Serial.print("Conectando ao Broker MQTT...");
    String clientId = "ESP32_RecifeLabs_" + deviceId;

    if (client.connect(clientId.c_str(), statusTopic.c_str(), 0, true,
                       "{\"status\":\"offline\"}")) {
      Serial.println("Conectado!");
      // Assina o topico para escutar os comandos vindos do navegador
      client.subscribe(MQTT_TOPIC);
      publishPresence("online", true);
      lastHeartbeat = millis();
    } else {
      Serial.print("Falha, rc=");
      Serial.print(client.state());
      Serial.println(" Tentando novamente em 3 segundos...");
      delay(3000);
    }
  }
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW); // Inicia desligado
  digitalWrite(RELAY_PIN, RELAY_OFF_LEVEL);
  pinMode(RELAY_PIN, OUTPUT);

  Serial.begin(115200);
  setupWiFi();

  deviceId = WiFi.macAddress();
  deviceId.replace(":", "");
  statusTopic = String(MQTT_STATUS_TOPIC_BASE) + deviceId;
  Serial.print("ID do dispositivo: ");
  Serial.println(deviceId);

  client.setServer(MQTT_BROKER, MQTT_PORT);
  client.setCallback(callback);
  client.setKeepAlive(60);
  client.setSocketTimeout(15);
}

void loop() {
  ensureWiFiConnected();

  if (!client.connected()) {
    reconnectMQTT();
  }
  client.loop(); // Mantem a conexao MQTT ativa e escutando mensagens

  if (millis() - lastHeartbeat >= HEARTBEAT_INTERVAL) {
    publishPresence("online", false);
    lastHeartbeat = millis();
  }
}
