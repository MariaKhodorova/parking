// Пины моторов
#define DIR_RIGHT 4 // пин направления правого мотора
#define SPEED_RIGHT 5 // пин скорости правого мотора (PWM)
#define DIR_LEFT 7 // пин направления левого мотора
#define SPEED_LEFT 6 // пин скорости левого мотора (PWM)

// Направления моторов
#define FORWARD_RIGHT LOW // правый мотор вперёд
#define BACKWARD_RIGHT HIGH // правый мотор назад
#define FORWARD_LEFT HIGH // левый мотор вперёд
#define BACKWARD_LEFT LOW // левый мотор назад

// Пины датчиков
#define SHARP_RIGHT A0 // боковой правый датчик
#define SHARP_FRONT A1 // передний датчик

// Параметры движения вдоль стены
const float TARGET_DIST_RIGHT = 15.0; // 15 см от правой стены

// Пороги срабатывания
const float FRONT_STOP_DIST = 10.0; // если спереди <= 10 см - это шлагбаум
const float RIGHT_OPEN_DIST = 21.0; // если справа > 21 см - стены нет

// Подтверждение парковочного места
// Датчик должен показать "нет стены" несколько раз подряд
// чтобы исключить случайные выбросы или маленькие ниши в стене
const int OPEN_CONFIRM_COUNT = 5; // сколько раз подряд должно быть > 21 см
int open_counter = 0; // текущий счётчик подтверждений (сбрасывается если стена появилась)

// Скорости (0-255)
const int BASE_SPEED = 110; // базовая скорость езды вдоль стены
const int MAX_SPEED = 180; // максимальная скорость (ограничение для PID)
const int TURN_SPEED = 100; // скорость поворота на 90 при парковке
const int REVERSE_SPEED = 100; // скорость движения назад при парковке

// Поправка левого мотора
// Если машинка тянет вправо, то увеличиваем
// Если тянет влево, то уменьшаем
const int LEFT_TRIM = 30;

// Время движения вперёд после обнаружения места, до начала поворота (мс)
const int CREEP_TIME = 200;

// Время поворота на месте (мс)
const int TURN_TIME = 1000;

// Время движения назад (мс). Финальный въезд в парковочное место
const int REVERSE_TIME = 2000;

// PID регулятор для езды вдоль стены
// PID удерживает дистанцию TARGET_DIST_RIGHT от правой стены
float Kp = 2.5; // пропорциональный коэффициент, реакция на текущую ошибку
float Ki = 0.0; // интегральный коэффициент, компенсация накопленной ошибки
float Kd = 1.2; // дифференциальный коэффициент, сглаживает резкие движения
float prev_error = 0; // ошибка на предыдущем шаге (для расчёта производной)
float integral = 0; // накопленная сумма ошибок (для интегральной части)

// Состояния машинки
enum State {
  // 0 - едем вдоль стены, ищем место
  DRIVE,
  // 1 - чуть вперёд после нахождения места
  PARKING_CREEP,
  // 2 - поворот на 90 влево
  PARKING_TURN,
  // 3 - едем назад в парковочное место
  PARKING_REVERSE,
  // 4 - парковка завершена, стоп навсегда
  DONE
};
State state = DRIVE;

// Возвращает расстояние в сантиметрах
float readDistance(int pin) {
  float sum = 0;
  for (int i = 0; i < 3; i++) {
    // Берём среднее из 3 измерений чтобы убрать шум датчика
    int raw = analogRead(pin);                     // сырое значение АЦП: 0-1023
    if (raw < 10) return 999.0;                    // нет отражения значит объекта нет
    float voltage = raw * (5.0 / 1023.0);          // переводим в вольты
    float dist = 27.86 * pow(voltage, -1.15);      // формула датчика (см)
    sum += constrain(dist, 5.0, 80.0);
    delay(5);
  }
  return sum / 3.0; // среднее из трёх измерений
}

// Управление моторами
void motorMove(bool rDir, int rSpd, bool lDir, int lSpd) {
  digitalWrite(DIR_RIGHT, rDir);
  digitalWrite(DIR_LEFT, lDir);
  analogWrite(SPEED_RIGHT, rSpd);
  analogWrite(SPEED_LEFT, lSpd);
}

void stopMotors() {
  analogWrite(SPEED_RIGHT, 0);
  analogWrite(SPEED_LEFT, 0);
}

// PID регулятор
int computePID(float dist_right) {
  float error = TARGET_DIST_RIGHT - dist_right;
  // error > 0: слишком далеко от стены, поворачиваем вправо
  // error < 0: слишком близко к стене, поворачиваем влево

  integral += error;
  integral = constrain(integral, -50, 50); // ограничение чтобы не накапливался

  float derivative = error - prev_error; // скорость изменения ошибки
  prev_error = error;

  float output = Kp * error + Ki * integral + Kd * derivative;
  return (int)constrain(output, -40, 40); // ограничиваем поправку
}

// Езда вдоль правой стены с PID
void followWallRight(float dist_right) {
  int correction = computePID(dist_right);

  // correction > 0: далеко от стены -> правый медленнее, левый быстрее (поворот вправо)
  // correction < 0: близко к стене -> правый быстрее, левый медленнее (поворот влево)
  int right_speed = constrain(BASE_SPEED - correction, 0, MAX_SPEED);
  int left_speed = constrain(BASE_SPEED + LEFT_TRIM + correction, 0, MAX_SPEED);

  motorMove(FORWARD_RIGHT, right_speed, FORWARD_LEFT, left_speed);
}


void setup() {
  pinMode(DIR_RIGHT, OUTPUT);
  pinMode(DIR_LEFT, OUTPUT);
  pinMode(SPEED_RIGHT, OUTPUT);
  pinMode(SPEED_LEFT, OUTPUT);

  delay(2000); // ждём 2 сек после включения. стабилизация питания от аккумулятора
  Serial.begin(9600);
  Serial.println("Система парковки запущена");
}


void loop() {
  if (state == DONE) {
    stopMotors();
    return; // программа завершена, стоим до перезапуска
  }

  float dist_right = readDistance(SHARP_RIGHT);
  float dist_front = readDistance(SHARP_FRONT);

  Serial.print("Right: "); Serial.print(dist_right);
  Serial.print(" cm | Front: "); Serial.print(dist_front);
  Serial.print(" cm | Cnt: "); Serial.print(open_counter);
  Serial.print(" | State: "); Serial.println(state);

  switch (state) {

    case DRIVE:
      // Шлагбаум или препятствие спереди. стоим и ждём пока не уберётся
      if (dist_front <= FRONT_STOP_DIST) {
        stopMotors();
        open_counter = 0;
        delay(100);
        break;
      }

      // Проверяем есть ли парковочное место справа
      if (dist_right > RIGHT_OPEN_DIST) {
        open_counter++; // стены нет, увеличиваем счётчик
      } else {
        open_counter = 0; // стена есть, сбрасываем, едем дальше
      }

      // Начинаем парковку только после 5 подтверждений подряд
      if (open_counter >= OPEN_CONFIRM_COUNT) {
        Serial.println("Парковочное место найдено. Начинаем парковку.");
        stopMotors();
        open_counter = 0;
        delay(300);
        state = PARKING_CREEP;
        break;
      }

      followWallRight(dist_right); // едем вдоль стены с PID
      break;

    case PARKING_CREEP:
      // Едем чуть вперёд чтобы машинка поравнялась с местом
      motorMove(FORWARD_RIGHT, BASE_SPEED, FORWARD_LEFT, BASE_SPEED + LEFT_TRIM);
      delay(CREEP_TIME);
      stopMotors();
      delay(200);
      state = PARKING_TURN;
      break;

    case PARKING_TURN:
      // Поворот на 90 влево на месте
      // Правое колесо вперёд, левое назад
      motorMove(FORWARD_RIGHT, TURN_SPEED, BACKWARD_LEFT, TURN_SPEED);
      delay(TURN_TIME);
      stopMotors();
      delay(200);
      state = PARKING_REVERSE;
      break;

    case PARKING_REVERSE:
      // Едем назад в парковочное место
      motorMove(BACKWARD_RIGHT, REVERSE_SPEED, BACKWARD_LEFT, REVERSE_SPEED + LEFT_TRIM);
      delay(REVERSE_TIME);
      stopMotors();
      Serial.println("Парковка завершена!");
      state = DONE;
      break;

    case DONE:
      stopMotors();
      break;
  }

  delay(30);
}
