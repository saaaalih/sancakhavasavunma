/* 
 * PROJE: SANCAK HAVA SAVUNMA SİSTEMİ
 * KART: Arduino MEGA 2560
 * GÖREV: Ana Kontrolcü (Motor Sürücü + PID + Haberleşme Merkezi)
 */

#include <PID_v1.h>
#include <Wire.h>

// ================================================================
// 1. PIN TANIMLAMALARI (Donanım Bağlantıları)
// ================================================================

// --- Motor 1: PAN (Yanal Hareket) ---
#define PAN_RPWM 8   // Hız (PWM)
#define PAN_LPWM 9   // Hız (PWM)
#define PAN_R_EN 22  // Yön/Enable
#define PAN_L_EN 23  // Yön/Enable
#define PAN_ENC_A 2  // Enkoder A (Kesme Pini INT0)
#define PAN_ENC_B 3  // Enkoder B (Kesme Pini INT1)

// --- Motor 2: TILT (Yükseliş Hareketi) ---
#define TILT_RPWM 10  // Hız (PWM)
#define TILT_LPWM 11  // Hız (PWM)
#define TILT_R_EN 24  // Yön/Enable
#define TILT_L_EN 25  // Yön/Enable
#define TILT_ENC_A 18 // Enkoder A (Kesme Pini INT5)
#define TILT_ENC_B 19 // Enkoder B (Kesme Pini INT4)

// --- Diğer ---
#define ESTOP_PIN 30      // Acil Durdurma Butonu (Pull-up yapılacak)
#define FIRE_PIN 31       // Ateşleme Rölesi/Mosfet
#define I2C_SLAVE_ADDR 9  // Nano'nun I2C Adresi

// ================================================================
// 2. GLOBAL DEĞİŞKENLER VE AYARLAR
// ================================================================

// --- Durum Makinesi (State Machine) ---
enum SystemState {
  STATE_STARTUP,  // Başlangıç ayarları
  STATE_IDLE,     // Boşta, komut bekliyor (Frenli)
  STATE_MANUAL,   // Nano'dan gelen Joystick ile kontrol
  STATE_AUTO,     // Raspberry Pi'den gelen veri ile kontrol
  STATE_ESTOP     // ACİL DURDURMA (Her şey kilitli)
};
SystemState currentState = STATE_STARTUP;

// --- Enkoder Pozisyonları (Kesme içinde değiştiği için 'volatile') ---
volatile long panPos = 0;
volatile long tiltPos = 0;

// --- PID Değişkenleri ---
// NOT: Kp, Ki, Kd değerleri donanımına göre DENEME-YANILMA ile bulunmalıdır!
double panSetpoint, panInput, panOutput;
double panKp = 2.0, panKi = 0.5, panKd = 0.1; 
PID panPID(&panInput, &panOutput, &panSetpoint, panKp, panKi, panKd, DIRECT);

double tiltSetpoint, tiltInput, tiltOutput;
double tiltKp = 3.0, tiltKi = 0.8, tiltKd = 0.2;
PID tiltPID(&tiltInput, &tiltOutput, &tiltSetpoint, tiltKp, tiltKi, tiltKd, DIRECT);

// --- Haberleşme Tamponları ---
char serialBuffer[1]; // RPi'den gelen veri için
int serialIndex = 0;
unsigned long lastI2CTime = 0; // Nano okuma zamanlaması için

// ================================================================
// 3. SETUP (KURULUM)
// ================================================================
void setup() {
  Serial.begin(115200); // RPi ile hızlı haberleşme
  Wire.begin();         // I2C Master olarak başlat

  // -- Pin Ayarları --
  pinMode(PAN_RPWM, OUTPUT); pinMode(PAN_LPWM, OUTPUT);
  pinMode(PAN_R_EN, OUTPUT); pinMode(PAN_L_EN, OUTPUT);
  pinMode(TILT_RPWM, OUTPUT); pinMode(TILT_LPWM, OUTPUT);
  pinMode(TILT_R_EN, OUTPUT); pinMode(TILT_L_EN, OUTPUT);
  
  pinMode(PAN_ENC_A, INPUT_PULLUP); pinMode(PAN_ENC_B, INPUT_PULLUP);
  pinMode(TILT_ENC_A, INPUT_PULLUP); pinMode(TILT_ENC_B, INPUT_PULLUP);
  
  pinMode(ESTOP_PIN, INPUT_PULLUP); // Butona basılınca LOW olacak
  pinMode(FIRE_PIN, OUTPUT); digitalWrite(FIRE_PIN, LOW);

  // -- Kesme (Interrupt) Ayarları --
  attachInterrupt(digitalPinToInterrupt(PAN_ENC_A), readPanEnc, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PAN_ENC_B), readPanEnc, CHANGE);
  attachInterrupt(digitalPinToInterrupt(TILT_ENC_A), readTiltEnc, CHANGE);
  attachInterrupt(digitalPinToInterrupt(TILT_ENC_B), readTiltEnc, CHANGE);

  // -- PID Başlatma --
  panPID.SetMode(AUTOMATIC);
  panPID.SetOutputLimits(-255, 255); // Motor sürücü PWM aralığı
  panPID.SetSampleTime(10); // 10ms'de bir hesapla

  tiltPID.SetMode(AUTOMATIC);
  tiltPID.SetOutputLimits(-255, 255);
  tiltPID.SetSampleTime(10);

  // Başlangıçta olduğumuz yeri "0" kabul edelim (Homing yapılmadığı sürece)
  panSetpoint = 0;
  tiltSetpoint = 0;

  Serial.println("SISTEM BASLATILDI: IDLE MOD");
  currentState = STATE_IDLE;
}

// ================================================================
// 4. MAIN LOOP (ANA DÖNGÜ)
// ================================================================
void loop() {
  // --- 1. Güvenlik Kontrolü (Her döngünün en başında!) ---
  if (digitalRead(ESTOP_PIN) == LOW) { // Butona basıldı (LOW)
    currentState = STATE_ESTOP;
  }

  // --- 2. PID Girişlerini Güncelle ---
  panInput = panPos;
  tiltInput = tiltPos;

  // --- 3. Durum Makinesi (State Machine) ---
  switch (currentState) {
    
    case STATE_IDLE:
      stopMotors(); // Motorları kilitle (PID çalışmaz, fren yapar)
      checkSerialCommands(); // RPi'den "AUTO" komutu bekle
      checkManualSwitch();   // Nano'dan veri gelirse MANUEL'e geç
      break;

    case STATE_MANUAL:
      readJoystickFromNano(); // Nano'dan I2C verisi al, Setpoint'i güncelle
      panPID.Compute();       // PID Hesapla
      tiltPID.Compute();
      driveMotors();          // Motorları sür
      checkSerialCommands();  // RPi araya girerse AUTO'ya geçebilir
      break;

    case STATE_AUTO:
      checkSerialCommands();  // RPi'den hedef koordinat al, Setpoint'i güncelle
      panPID.Compute();
      tiltPID.Compute();
      driveMotors();
      // Ateşleme kontrolü burada yapılabilir (Bölüm 7.4)
      break;

    case STATE_ESTOP:
      // Donanımsal Kilitleme
      digitalWrite(PAN_R_EN, LOW); digitalWrite(PAN_L_EN, LOW);
      digitalWrite(TILT_R_EN, LOW); digitalWrite(TILT_L_EN, LOW);
      digitalWrite(FIRE_PIN, LOW);
      Serial.println("!!! ACIL DURDURMA AKTIF!!! Reset gerekir.");
      delay(1000); // Seri portu spamlamamak için bekleme
      break;
  }
}

// ================================================================
// 5. YARDIMCI FONKSİYONLAR
// ================================================================

// --- Motor Sürücü Fonksiyonu ---
void driveMotor(int rpwm_pin, int lpwm_pin, int r_en_pin, int l_en_pin, double pidOut) {
  int pwmVal = (int)fabs(pidOut);
  if (pwmVal > 255) pwmVal = 255;

  // PID çıkışı çok küçükse motoru zorlama (Deadzone engelleme)
  if (pwmVal < 10) { 
    digitalWrite(r_en_pin, HIGH); digitalWrite(l_en_pin, HIGH); // Fren
    analogWrite(rpwm_pin, 0); analogWrite(lpwm_pin, 0);
    return;
  }

  if (pidOut > 0) { // İLERİ
    digitalWrite(r_en_pin, HIGH); digitalWrite(l_en_pin, HIGH); // Enable
    analogWrite(rpwm_pin, pwmVal); analogWrite(lpwm_pin, 0);
  } else { // GERİ
    digitalWrite(r_en_pin, HIGH); digitalWrite(l_en_pin, HIGH); // Enable
    analogWrite(rpwm_pin, 0); analogWrite(lpwm_pin, pwmVal);
  }
}

void driveMotors() {
  driveMotor(PAN_RPWM, PAN_LPWM, PAN_R_EN, PAN_L_EN, panOutput);
  driveMotor(TILT_RPWM, TILT_LPWM, TILT_R_EN, TILT_L_EN, tiltOutput);
}

void stopMotors() {
  // Hızlı Fren (Enable HIGH, PWM 0)
  digitalWrite(PAN_R_EN, HIGH); digitalWrite(PAN_L_EN, HIGH);
  analogWrite(PAN_RPWM, 0); analogWrite(PAN_LPWM, 0);
  
  digitalWrite(TILT_R_EN, HIGH); digitalWrite(TILT_L_EN, HIGH);
  analogWrite(TILT_RPWM, 0); analogWrite(TILT_LPWM, 0);
}

// --- Enkoder Kesme Fonksiyonları (ISR) ---
void readPanEnc() {
  // Basit ve hızlı okuma
  if (digitalRead(PAN_ENC_A) == digitalRead(PAN_ENC_B)) {
    panPos++;
  } else {
    panPos--;
  }
}

void readTiltEnc() {
  if (digitalRead(TILT_ENC_A) == digitalRead(TILT_ENC_B)) {
    tiltPos++;
  } else {
    tiltPos--;
  }
}

// --- I2C ile Nano'dan Joystick Okuma ---
void readJoystickFromNano() {
  // Her 50ms'de bir oku (Çok sık okuyup I2C hattını yorma)
  if (millis() - lastI2CTime < 50) return;
  lastI2CTime = millis();

  Wire.requestFrom(I2C_SLAVE_ADDR, 2); // 2 Byte iste (X ve Y)
  
  if (Wire.available() >= 2) {
    byte joyX = Wire.read();
    byte joyY = Wire.read();

    // Joystick 0-255 arası gelir. 127 merkezdir.
    // Setpoint'i kaydırarak pozisyon kontrolü yapıyoruz.
    
    // Pan Kontrolü
    if (joyX > 140) panSetpoint += 50; // Sağa çevir
    if (joyX < 110) panSetpoint -= 50; // Sola çevir
    
    // Tilt Kontrolü
    if (joyY > 140) tiltSetpoint += 30; // Yukarı
    if (joyY < 110) tiltSetpoint -= 30; // Aşağı
  }
}

void checkManualSwitch() {
  // Bu basit bir mantık: Eğer IDLE moddaysak ve Joystick oynarsa MANUEL'e geç
  if (millis() - lastI2CTime < 100) return;
  Wire.requestFrom(I2C_SLAVE_ADDR, 2);
  if (Wire.available()) {
    byte x = Wire.read();
    byte y = Wire.read();
    if (abs(x - 127) > 20 |

| abs(y - 127) > 20) {
      currentState = STATE_MANUAL;
      Serial.println("MOD DEGISTI: MANUAL");
    }
  }
}

// --- RPi Seri Veri Okuma ---
// Beklenen Format: "<A,1000,500>" (A=Auto, PanHedef, TiltHedef)
// Beklenen Format: "<M>" (Manuel Mod)
void checkSerialCommands() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '<') { // Paket başı
      serialIndex = 0;
    } else if (c == '>') { // Paket sonu
      serialBuffer[serialIndex] = '\0'; // String bitir
      parseCommand(serialBuffer);
      serialIndex = 0;
    } else {
      if (serialIndex < 63) serialBuffer[serialIndex++] = c;
    }
  }
}

void parseCommand(char* cmd) {
  char* token = strtok(cmd, ",");
  if (token == NULL) return;

  if (token == 'A') { // Otonom Mod
    currentState = STATE_AUTO;
    char* panStr = strtok(NULL, ",");
    char* tiltStr = strtok(NULL, ",");
    if (panStr && tiltStr) {
      // Gelen veriyi PID hedefi yap
      panSetpoint = atof(panStr); 
      tiltSetpoint = atof(tiltStr);
      // Serial.println("Hedef Guncellendi");
    }
  } 
  else if (token == 'M') { // Manuel Mod
    currentState = STATE_MANUAL;
    Serial.println("Komutla MANUEL Moda Gecildi");
  }
  else if (token == 'F') { // Fire (Ateş)
     // Ateşleme kodu buraya
  }
}