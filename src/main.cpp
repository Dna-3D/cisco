#include <Adafruit_GFX.h>    
#include <Adafruit_ST7735.h> 
#include <SPI.h>
#include <ESP32Servo.h>
#include <BluetoothSerial.h>

// Pins for 1.8" ST7735 LCD
#define TFT_CS     5
#define TFT_RST    4 
#define TFT_DC     2
#define SERVO_PIN  22

// L298N Motor Driver Pins
#define IN1  26  // Left Motor
#define IN2  25  // Left Motor
#define IN3  32  // Right Motor
#define IN4  33  // Right Motor

Adafruit_ST7735 tft = Adafruit_ST7735(TFT_CS, TFT_DC, TFT_RST);
Servo myServo;
BluetoothSerial SerialBT;

// --- GLOBAL COORDINATES & STATE ---
int cx = 80; 
int cy = 64; 

float curX = 80, curY = 64, pX = 80, pY = 64;
float tarX = 80, tarY = 64;
float pupSize = 8, pPupSize = 8, pulseDir = 0.25;

int mood = 0; // 0: Curious (Cyan), 1: Angry (Red), 2: Audio (Magenta)
unsigned long lastAction = 0;

// Blink logic
bool isBlinking = false;
unsigned long nextBlinkTime = 3000;

// Motor state
char lastMotorCmd = 'S';

// --- FUNCTION PROTOTYPES ---
void drawStaticRings(uint16_t color);
void drawIris(int x, int y, int pSize, uint16_t color);
void drawAngryBrow(uint16_t color);
void drawAudioSpectrum();
void motorForward();
void motorBackward();
void motorLeft();
void motorRight();
void motorStop();
void processBluetoothCommand(char cmd);

void setup() {
  Serial.begin(115200);
  
  // Initialize Bluetooth
  SerialBT.begin("SENTRIX");
  Serial.println("Bluetooth started! Device name: SENTRIX");

  // Setup motor pins
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  motorStop(); // Start stopped
  
  // ESP32 Servo Timer Allocation
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1); 
  tft.fillScreen(ST7735_BLACK);

  myServo.setPeriodHertz(50);
  myServo.attach(SERVO_PIN, 500, 2400);
  myServo.write(90); 
  
  // Initial draw
  drawStaticRings(ST7735_CYAN);
  nextBlinkTime = millis() + 2000;
}

void loop() {
  unsigned long now = millis();

  // --- BLUETOOTH COMMAND HANDLING ---
  if (SerialBT.available()) {
    char cmd = SerialBT.read();
    // Ignore newline/carriage return characters
    if (cmd != '\n' && cmd != '\r') {
      processBluetoothCommand(cmd);
    }
  }

  // --- 1. MODE & TARGET LOGIC ---
  if (now - lastAction > 4500) {
    lastAction = now;
    int prevMood = mood;
    mood = random(0, 3); 
    
    // If mood changes, wipe the center and update rings
    if (mood != prevMood) {
      tft.fillScreen(ST7735_BLACK); 
      uint16_t ringCol = (mood == 1) ? ST7735_RED : (mood == 2 ? ST7735_MAGENTA : ST7735_CYAN);
      drawStaticRings(ringCol);
    }

    if (mood == 0) { // Curious look-around
      tarX = random(68, 92);
      tarY = random(58, 70);
    } else {
      tarX = 80; tarY = 64; // Centered
    }
  }

  // --- 2. BLINK LOGIC ---
  if (mood != 2 && now > nextBlinkTime) {
    isBlinking = true;
    if (now > nextBlinkTime + 120) {
      isBlinking = false;
      nextBlinkTime = now + random(3000, 7000);
      uint16_t ringCol = (mood == 1) ? ST7735_RED : ST7735_CYAN;
      drawStaticRings(ringCol);
    }
  }

  // Smoothing movement
  pX = curX; pY = curY; pPupSize = pupSize;
  curX += (tarX - curX) * 0.15;
  curY += (tarY - curY) * 0.15;
  pupSize += pulseDir;
  if (pupSize > 13 || pupSize < 7) pulseDir *= -1;

  // --- 3. MODE-BASED RENDERING ---
  if (isBlinking) {
    tft.fillCircle(cx, cy, 38, ST7735_BLACK);
    tft.drawFastHLine(cx - 38, cy, 76, (mood == 1 ? ST7735_RED : ST7735_CYAN));
  } 
  else {
    switch (mood) {
      case 0: // CURIOUS (Cyan Eye, No Brow)
        drawIris((int)pX, (int)pY, (int)pPupSize, ST7735_BLACK); // Clean old iris
        drawIris((int)curX, (int)curY, (int)pupSize, ST7735_CYAN);
        myServo.write(90); 
        break;

      case 1: // ANGRY (Red Eye + Heavy Brow)
        drawIris((int)pX, (int)pY, (int)pPupSize, ST7735_BLACK); 
        drawIris((int)curX, (int)curY, (int)pupSize, ST7735_RED);
        drawAngryBrow(ST7735_RED);
        myServo.write(90); 
        break;

      case 2: // AUDIO (Bouncing Bars + Waving Arm)
        drawAudioSpectrum();
        myServo.write(90 + sin(now * 0.008) * 60); 
        break;
    }
  }

  delay(20); 
}

// --- MOTOR CONTROL FUNCTIONS ---

void motorForward() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  lastMotorCmd = 'F';
}

void motorBackward() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  lastMotorCmd = 'B';
}

void motorLeft() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  lastMotorCmd = 'L';
}

void motorRight() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  lastMotorCmd = 'R';
}

void motorStop() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
  lastMotorCmd = 'S';
}

void processBluetoothCommand(char cmd) {
  switch (cmd) {
    case 'F':
    case 'f':
      motorForward();
      SerialBT.println("Moving Forward");
      break;
    case 'B':
    case 'b':
      motorBackward();
      SerialBT.println("Moving Backward");
      break;
    case 'L':
    case 'l':
      motorLeft();
      SerialBT.println("Turning Left");
      break;
    case 'R':
    case 'r':
      motorRight();
      SerialBT.println("Turning Right");
      break;
    case 'S':
    case 's':
      motorStop();
      SerialBT.println("Stopped");
      break;
    default:
      SerialBT.print("Unknown command: ");
      SerialBT.println(cmd);
      break;
  }
}

// --- RENDER FUNCTIONS ---

void drawStaticRings(uint16_t color) {
  // Clear ring paths
  tft.drawCircle(cx, cy, 55, ST7735_BLACK);
  
  // 4px Thick Outer Rings
  for(int i = 0; i < 4; i++) {
    tft.drawCircle(cx, cy, 55 - i, color); // Outer 1
    tft.drawCircle(cx, cy, 44 - i, color); // Outer 2
  }

  // Broken Line Circle (Middle Ring)
  for (int i = 0; i < 360; i += 30) {
    float a1 = i * DEG_TO_RAD, a2 = (i + 15) * DEG_TO_RAD;
    tft.drawLine(cx + cos(a1)*49, cy + sin(a1)*49, cx + cos(a2)*49, cy + sin(a2)*49, color);
    tft.drawLine(cx + cos(a1)*48, cy + sin(a1)*48, cx + cos(a2)*48, cy + sin(a2)*48, color);
  }
}

void drawIris(int x, int y, int pSize, uint16_t color) {
  // 8px Thick Iris Ring
  for(int i = 0; i < 8; i++) {
    tft.drawCircle(x, y, 24 - i, color);
  }
  // Pulsing Pupil (White unless erasing)
  uint16_t pupCol = (color == ST7735_BLACK) ? ST7735_BLACK : ST7735_WHITE;
  tft.fillCircle(x, y, pSize, pupCol);
}

void drawAngryBrow(uint16_t color) {
  // 10px Thick aggressive V
  for(int i = 0; i < 10; i++) {
    tft.drawLine(5, 12 + i, cx, 42 + i, color);
    tft.drawLine(cx, 42 + i, 155, 12 + i, color);
  }
}

void drawAudioSpectrum() {
  int bx = cx - 24; 
  int by = cy - 18;
  tft.fillRect(bx, by, 50, 40, ST7735_BLACK); // Quick clear iris area
  
  for (int i = 0; i < 6; i++) {
    int h = random(6, 36);
    // Draw bouncing magenta bars
    tft.fillRect(bx + (i * 8) + 2, (by + 20) - (h / 2), 5, h, ST7735_MAGENTA);
  }
}