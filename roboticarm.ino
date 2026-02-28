#include <WiFiS3.h>
#include <Servo.h>

Servo servoRotation;
Servo servoUpDown;
Servo servoClaw;

// Target and current positions
int targetRotation = -1, targetUpDown = -1, targetClaw = -1;
int currentRotation = 90, currentUpDown = 90, currentClaw = 15;

// Timers for debounce
unsigned long lastChangeRot = 0, lastChangeUp = 0, lastChangeClaw = 0;
const unsigned long delayTime = 50; // 0.05 seconds debounce (very responsive)

// Motion smoothing speed
const int servoStep = 2;    // smaller = smoother
const int stepDelay = 15;   // ms between steps (used only for rotation & up/down)

// Wi-Fi settings
char ssid[] = "RoboticArm_AP";
char pass[] = "12345678";

WiFiServer server(80);

void setup() {
  Serial.begin(115200);

  servoRotation.attach(3);
  servoUpDown.attach(5);
  servoClaw.attach(6);

  WiFi.beginAP(ssid, pass);
  Serial.println("Access Point started");
  Serial.print("SSID: "); Serial.println(ssid);
  Serial.println("Go to http://192.168.4.1");

  server.begin();
}

void loop() {
  WiFiClient client = server.available();
  if (client) {
    String req = client.readStringUntil('\r');
    client.flush();

    if (req.indexOf("/set?") != -1) {
      int rot = getValue(req, "rotation");
      int up = getValue(req, "updown");
      int claw = getValue(req, "claw");

      unsigned long now = millis();
      if (rot != -1) { targetRotation = rot; lastChangeRot = now; }
      if (up != -1)  { targetUpDown = up;  lastChangeUp = now; }
      if (claw != -1){ targetClaw = claw;  lastChangeClaw = now; }

      client.println("HTTP/1.1 204 No Content");
      client.println("Connection: close");
      client.println();
      client.stop();
      return;
    }
    sendWebPage(client);
    client.stop();
  }

  unsigned long now = millis();

  // Base rotation (smooth)
  if (targetRotation != -1 && (now - lastChangeRot > delayTime) && targetRotation != currentRotation) {
    moveServoSmooth(servoRotation, currentRotation, targetRotation);
    currentRotation = targetRotation;
  }

  // Up/down (smooth)
  if (targetUpDown != -1 && (now - lastChangeUp > delayTime) && targetUpDown != currentUpDown) {
    moveServoSmooth(servoUpDown, currentUpDown, targetUpDown);
    currentUpDown = targetUpDown;
  }

  // Claw (instant, no delay)
  if (targetClaw != -1 && (now - lastChangeClaw > delayTime) && targetClaw != currentClaw) {
    servoClaw.write(targetClaw);
    currentClaw = targetClaw;
  }
}

// Smooth servo movement (used for rotation + up/down only)
void moveServoSmooth(Servo &servo, int fromPos, int toPos) {
  if (fromPos == toPos) return;
  int step = (toPos > fromPos) ? servoStep : -servoStep;
  for (int pos = fromPos; (step > 0 ? pos <= toPos : pos >= toPos); pos += step) {
    servo.write(pos);
    delay(stepDelay);
  }
  servo.write(toPos);
}

int getValue(String data, String key) {
  int start = data.indexOf(key + "=");
  if (start == -1) return -1;
  start += key.length() + 1;
  int end = data.indexOf("&", start);
  if (end == -1) end = data.length();
  return data.substring(start, end).toInt();
}

void sendWebPage(WiFiClient &client) {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Robotic Arm Controller</title>
<style>
  body {
    font-family: Poppins, sans-serif;
    background: radial-gradient(circle at top left, #1f1f1f, #111);
    color: #fff;
    text-align: center;
    margin: 0;
    padding: 25px;
  }
  h1 { font-size: 26px; margin-bottom: 20px; }
  .slider-container {
    margin: 20px auto;
    width: 80%;
    max-width: 400px;
    background: rgba(255,255,255,0.08);
    padding: 20px;
    border-radius: 15px;
    backdrop-filter: blur(10px);
    box-shadow: 0 4px 15px rgba(0,0,0,0.4);
  }
  label { display: block; margin-bottom: 10px; font-size: 18px; }
  input[type=range] {
    width: 100%;
    accent-color: #00ff99;
  }
  span {
    display: block;
    font-size: 16px;
    margin-top: 5px;
  }
</style>
<script>
function sendServoData(param, val){
  fetch(`/set?${param}=${val}`);
  document.getElementById(param+'_val').innerText = val + '°';
}
window.onload=()=>{
  sendServoData('rotation',document.getElementById('rotation').value);
  sendServoData('updown',document.getElementById('updown').value);
  sendServoData('claw',document.getElementById('claw').value);
};
</script>
</head>
<body>
<h1>🤖 Robotic Arm Controller</h1>

<div class="slider-container">
  <label>Base Rotation</label>
  <input id="rotation" type="range" min="0" max="180" value="90" oninput="sendServoData('rotation',this.value)">
  <span id="rotation_val">90°</span>
</div>

<div class="slider-container">
  <label>Up / Down</label>
  <input id="updown" type="range" min="0" max="180" value="90" oninput="sendServoData('updown',this.value)">
  <span id="updown_val">90°</span>
</div>

<div class="slider-container">
  <label>Claw</label>
  <input id="claw" type="range" min="15" max="90" value="15" oninput="sendServoData('claw',this.value)">
  <span id="claw_val">15°</span>
</div>

</body>
</html>
)rawliteral";

  client.println("HTTP/1.1 200 OK");
  client.println("Content-Type: text/html");
  client.println("Connection: close");
  client.println();
  client.println(html);
}
