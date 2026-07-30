#define _LCD_TYPE 1
#include <I2C_LiquidCrystal_RUS.h>

const int BUTTON_PIN = 2;
const int BUZZER_PIN = 9;
const int LED_PIN    = 10;

const unsigned long PLANT_DURATION = 5000;
const unsigned long DEFUSE_DURATION = 10000;
const unsigned long RESET_DURATION = 3000;
const unsigned int BEEP_TIME = 50;
const unsigned int MAX_SECONDS = 40;

bool plantingReset = true;
bool defusingReset = true; 
bool resetReset = true;
bool is_start = true;
unsigned int seconds = MAX_SECONDS;
int lastFilled = -1;

unsigned long startTime;
unsigned long resetStartTime;
unsigned long plantingStartTime;
unsigned long defusingStartTime;
unsigned long ledStartTimeInterval;
unsigned long ledStartTimeBeep;

int percent = 0;

bool buttonFlag = false;

I2C_LiquidCrystal_RUS lcd(0x27, 16, 2);

enum States {
  IDLE,
  COUNTING,
  T_WIN,
  CT_WIN
};

enum SubStates {
  NONE,
  PLANTING,
  DEFUSING
};

enum States state = IDLE;
enum SubStates subState = NONE;

void setup() {
  lcd.init();
  lcd.backlight();
  
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  Serial.begin(9600);
}

void showProgress(int percentN) {
  lcd.setCursor(0, 1);
  int filled = map(percentN, 0, 100, 0, 16);
  
  if (filled == lastFilled) return;
  lastFilled = filled;
  
  for (int i = 0; i < 16; i++) {
    lcd.write(i < filled ? 255 : ' '); 
  }
}

void updateDisplay(int percent, int seconds) {
  switch (state) {
    case IDLE:
      lcd.setCursor(0, 0);
      lcd.print("Бомба"); 
      lcd.setCursor(0, 1);
      lcd.print("не заложена...  ");
      break;

    case T_WIN:
      lcd.setCursor(0, 0);
      lcd.print("Террористы WIN! ");
      lcd.setCursor(0, 1);
      lcd.print("Игра окончена.  ");
      break;

    case CT_WIN:
      lcd.setCursor(0, 0);
      lcd.print("Спецназ WIN!    ");
      lcd.setCursor(0, 1);
      lcd.print("Игра окончена.  ");
      break;

    case COUNTING:
      lcd.setCursor(0, 0);
      lcd.print("До взрыва:");
      String s = String(seconds) + " секунд ";
      lcd.setCursor(0, 1);
      lcd.print(s);
      break;
  }
}

void loop() {
  if (digitalRead(BUTTON_PIN) == HIGH) {
    if (buttonFlag && (state == COUNTING)) {
      subState = DEFUSING;
      Serial.println("Button is holded.");
    }
    else if (buttonFlag && (state == IDLE)) {
      subState = PLANTING;
    } 
    else if (buttonFlag && (state == T_WIN || state == CT_WIN)) {
      if (resetReset) {
          resetStartTime = millis();
          resetReset = false;
      }
  
      unsigned long currentTime = millis();
      unsigned long elapsed = currentTime - resetStartTime;
    
      if (elapsed >= RESET_DURATION) {
          state = IDLE;
          buttonFlag = false;
          subState = NONE;
          percent = 0;
          lastFilled = -1;
          defusingReset = true;  
          plantingReset = true;
          resetReset = true;

          seconds = MAX_SECONDS;
          is_start = true;
          ledStartTimeInterval = 0;
          ledStartTimeBeep = 0;
          digitalWrite(LED_PIN, LOW);
          digitalWrite(BUZZER_PIN, LOW);

          lcd.clear();
      }
    }
    else if (!buttonFlag) {
      buttonFlag = true;
    
      Serial.println("Button is pressed.");
    }
  } else {
    if (buttonFlag) {
      buttonFlag = false;
      subState = NONE;
      percent = 0;
      lastFilled = -1;
      defusingReset = true;  
      plantingReset = true;
      resetReset = true;
      if (state == COUNTING || state == IDLE) {
        lcd.clear();
      }
    }

    Serial.println("Button isn't pressed.");
  }

  if (subState == DEFUSING) {
    if (defusingReset) {
        defusingStartTime = millis();
        defusingReset = false;
    }
    unsigned long currentTime = millis();
    unsigned long elapsed = currentTime - defusingStartTime;

    if (elapsed >= DEFUSE_DURATION) {
        defusingReset = true;
        state = CT_WIN;
        subState = NONE;
        digitalWrite(LED_PIN, LOW);
        digitalWrite(BUZZER_PIN, LOW);
        ledStartTimeInterval = 0;
        ledStartTimeBeep = 0;
        lcd.clear();
    } else {
      percent = (elapsed * 100) / DEFUSE_DURATION;
    }

    lcd.setCursor(0, 0);
    lcd.print("Обезвреживание..");
    showProgress(percent);
  }
  else if (subState == PLANTING) {
    if (plantingReset) {
      plantingStartTime = millis();
      plantingReset = false;
    }
    unsigned long currentTime = millis();
    unsigned long elapsed = currentTime - plantingStartTime;

    if (elapsed >= PLANT_DURATION) {
      lcd.setCursor(0, 0);
      lcd.print("Минирование...  ");
      showProgress(100);
      plantingReset = true;
      state = COUNTING;
      subState = NONE;
      lcd.clear();
    } else {
      int percent = (elapsed * 100) / PLANT_DURATION;
      lcd.setCursor(0, 0);
      lcd.print("Минирование...  ");
      showProgress(percent);
    }
  }

  if (state == COUNTING) {
    if (is_start) {
      startTime = millis(); 
    }
    unsigned long currentTime = millis();
    
    if (currentTime - startTime >= 1000) {
      seconds -= 1;
      startTime += 1000; 

      if (seconds <= 0) {
        Serial.println("Seconds <= 0!");
        state = T_WIN;
        seconds = 40;
        is_start = true;
        digitalWrite(LED_PIN, LOW);
        digitalWrite(BUZZER_PIN, LOW);
        ledStartTimeInterval = 0;
        ledStartTimeBeep = 0;
        lcd.clear();
        updateDisplay(0, seconds);
      }
    }

    // Выполняем мигание только если состояние всё ещё COUNTING (секунды > 0)
    if (state == COUNTING) {
      float fComplete = (float)seconds / MAX_SECONDS;
      float freq = 0.1 + 0.9 * fComplete;
      if (freq < 0.15) freq = 0.15;
      int led_interval = (int)(freq * 1000);

      if (currentTime - ledStartTimeInterval >= led_interval) {
        digitalWrite(LED_PIN, HIGH);
        digitalWrite(BUZZER_PIN, HIGH);
        ledStartTimeBeep = currentTime;
        ledStartTimeInterval = currentTime; // исправлено: теперь сбрасываем на текущее время
      }

      if (currentTime - ledStartTimeBeep >= BEEP_TIME) {
        digitalWrite(LED_PIN, LOW);
        digitalWrite(BUZZER_PIN, LOW);
      }

      if (subState != DEFUSING) {
        updateDisplay(0, seconds);
      }

      is_start = false;
    }
  }

  if (state == IDLE && (subState != PLANTING)) {
    updateDisplay(0, 0);
  }
  
  else if (state == T_WIN || state == CT_WIN ) {
    updateDisplay(0, 0);
  }

  delay(10);
}