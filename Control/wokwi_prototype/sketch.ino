#include <ESP32Servo.h>

#define PIN_TRIG 5
#define PIN_ECHO 18
#define PIN_CLIFF_INT 4
#define PIN_BTN_START 15
#define PIN_CARPET_ADC 34
#define PIN_SERVO_PROLEAP 13
#define PIN_SERVO_VERSALIFT 12
#define PIN_LED_RED 25
#define PIN_LED_BLUE 26
#define PIN_LED_GREEN 2

Servo servoProLeap;
Servo servoVersaLift;

volatile bool cliffDetected = false;
bool isCleaning = true;
bool lastBtnState = HIGH;

void IRAM_ATTR onCliffInterrupt() {
  cliffDetected = true;
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_CLIFF_INT, INPUT_PULLUP);
  pinMode(PIN_BTN_START, INPUT_PULLUP);

  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_BLUE, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);

  attachInterrupt(digitalPinToInterrupt(PIN_CLIFF_INT), onCliffInterrupt, FALLING);

  servoProLeap.attach(PIN_SERVO_PROLEAP);
  servoVersaLift.attach(PIN_SERVO_VERSALIFT);

  servoProLeap.write(0);
  servoVersaLift.write(90);

  Serial.println("[SYSTEM] Dreame X50 Ultra Complete (ESP32 Prototype) initialized.");
}

void loop() {
  // Обработка кнопки Пуск / Пауза
  bool btnState = digitalRead(PIN_BTN_START);
  if (lastBtnState == HIGH && btnState == LOW) {
    isCleaning = !isCleaning;
    Serial.println(isCleaning ? "[STATE] Цикл уборки ЗАПУЩЕН" : "[STATE] Цикл уборки НА ПАУЗЕ");
    delay(200);
  }
  lastBtnState = btnState;

  if (!isCleaning) {
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_BLUE, LOW);
    digitalWrite(PIN_LED_RED, LOW);
    delay(100);
    return;
  }

  // Приоритет 1: Аппаратное прерывание защиты от обрыва (Vishay VCNL4040)
  if (cliffDetected) {
    digitalWrite(PIN_LED_RED, HIGH);
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_BLUE, LOW);
    Serial.println("[ALARM] Обрыв! Экстренный тормоз колес (PWM=0), реверс 80 мм");
    delay(1500);
    cliffDetected = false;
    digitalWrite(PIN_LED_RED, LOW);
    return;
  }

  // Измерение дистанции / высоты проема (имитация VersaLift DToF + 3D-сканер)
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  long duration = pulseIn(PIN_ECHO, HIGH, 30000);
  long distMm = (duration > 0) ? (long)(duration * 0.34 / 2.0) : 999;

  // Чтение аналогового уровня УЗ-сенсора коврового покрытия (175 кГц)
  int carpetVal = analogRead(PIN_CARPET_ADC);

  // Приоритет 2: Активная кинематика (VersaLift и ProLeap через TI DRV8833)
  if (distMm > 0 && distMm < 110) {
    servoVersaLift.write(0);   // Опускание турели VersaLift на 22,0 мм
    servoProLeap.write(0);
    Serial.println("[KINEMATICS] Низкий проем (<110 мм): опускание лидара VersaLift");
  } else if (distMm >= 110 && distMm <= 160) {
    servoVersaLift.write(90);
    servoProLeap.write(65);    // Выдвижение опор ProLeap на 65 град.
    Serial.println("[KINEMATICS] Порог (<=60 мм): активация опор ProLeap");
  } else {
    servoVersaLift.write(90);
    servoProLeap.write(0);
  }

  // Приоритет 3: Адаптация к типу покрытия (турбина 20 000 Па + подъем мопов 10,5 мм)
  if (carpetVal > 2500) {
    digitalWrite(PIN_LED_BLUE, HIGH);
    digitalWrite(PIN_LED_GREEN, LOW);
  } else {
    digitalWrite(PIN_LED_BLUE, LOW);
    digitalWrite(PIN_LED_GREEN, HIGH);
  }

  delay(100);
}
