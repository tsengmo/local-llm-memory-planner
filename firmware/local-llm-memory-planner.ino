/*
 * local-llm-memory-planner.ino
 * 本地 LLM 記憶體規劃 — ESP32 伴隨監控/估算韌體 (MIT)
 * 用途: 主機以 MQTT/序列埠送入模型規格, ESP32 估算權重+KV cache 需求,
 *       以 LED 條/蜂鳴提示是否超出 VRAM, 並監測機殼溫度 (DS18B20)
 * 估算: weights_GB = params_B * bits/8 * 1.05(量化overhead)
 *       kv_GB = 2 * layers * kv_heads * head_dim * ctx * bytes * batch / 1e9
 * 指令(序列埠): p=7 q=4 c=8192 l=32 h=8 d=128 b=1 v=12  (v=可用VRAM GB)
 * MQTT 訂閱: local-llm/plan  (同上格式文字), 發布: local-llm/status JSON
 * 注意: 估算不含 runtime/碎片/多模態編碼器, 預留至少 10-20% 餘裕。
 */
#include <WiFi.h>
#include <PubSubClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>

const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
const char* MQTT_HOST = "192.168.1.10";
#define PIN_ONEWIRE 4
#define PIN_LED_OK 25
#define PIN_LED_WARN 26
#define PIN_BUZZER 27

struct Plan { float paramsB=7, bits=4, vramGB=12; long ctx=8192;
              int layers=32, kvHeads=8, headDim=128, batch=1, kvBytes=2; } plan;
OneWire oneWire(PIN_ONEWIRE); DallasTemperature sensors(&oneWire);
WiFiClient net; PubSubClient mqtt(net);

float weightsGB() { return plan.paramsB * plan.bits / 8.0 * 1.05; }
float kvGB() {
  double bytes = 2.0 * plan.layers * plan.kvHeads * plan.headDim *
                 plan.ctx * plan.kvBytes * plan.batch;
  return bytes / 1e9;
}
void report() {
  float w = weightsGB(), kv = kvGB(), total = w + kv;
  float usePct = total / plan.vramGB * 100.0;
  sensors.requestTemperatures();
  float caseC = sensors.getTempCByIndex(0);
  bool fits = total <= plan.vramGB * 0.90; // 預留 10% runtime 餘裕
  digitalWrite(PIN_LED_OK, fits ? HIGH : LOW);
  digitalWrite(PIN_LED_WARN, fits ? LOW : HIGH);
  char msg[256];
  snprintf(msg, sizeof(msg),
    "{\"weights_gb\":%.2f,\"kv_gb\":%.2f,\"total_gb\":%.2f,\"vram_gb\":%.1f,\"use_pct\":%.0f,\"fits\":%s,\"case_c\":%.1f}",
    w, kv, total, plan.vramGB, usePct, fits ? "true" : "false", caseC);
  Serial.println(msg);
  if (mqtt.connected()) mqtt.publish("local-llm/status", msg);
}
void parsePlan(String s) { // key=value 以空白分隔
  int i = 0;
  while (i < (int)s.length()) {
    int eq = s.indexOf('=', i); if (eq < 0) break;
    int sp = s.indexOf(' ', eq); if (sp < 0) sp = s.length();
    String k = s.substring(i, eq); float v = s.substring(eq+1, sp).toFloat();
    if (k=="p") plan.paramsB=v; else if (k=="q") plan.bits=v;
    else if (k=="c") plan.ctx=(long)v; else if (k=="l") plan.layers=(int)v;
    else if (k=="h") plan.kvHeads=(int)v; else if (k=="d") plan.headDim=(int)v;
    else if (k=="b") plan.batch=(int)v; else if (k=="v") plan.vramGB=v;
    i = sp + 1;
  }
  report();
}
void onMqtt(char* topic, byte* payload, unsigned int len) {
  String s; for (unsigned int i=0;i<len;i++) s += (char)payload[i];
  parsePlan(s);
}
void setup() {
  Serial.begin(115200); sensors.begin();
  pinMode(PIN_LED_OK, OUTPUT); pinMode(PIN_LED_WARN, OUTPUT); pinMode(PIN_BUZZER, OUTPUT);
  WiFi.mode(WIFI_STA); WiFi.begin(WIFI_SSID, WIFI_PASS);
  mqtt.setServer(MQTT_HOST, 1883); mqtt.setCallback(onMqtt);
  Serial.println("p=7 q=4 c=8192 l=32 h=8 d=128 b=1 v=12");
  report();
}
void loop() {
  if (WiFi.status()==WL_CONNECTED && !mqtt.connected() && mqtt.connect("llm-planner"))
    mqtt.subscribe("local-llm/plan");
  mqtt.loop();
  if (Serial.available()) parsePlan(Serial.readStringUntil('\n'));
  static unsigned long last=0;
  if (millis()-last > 30000) { last=millis(); report(); }
}
