
#define moonDisplayActive

#include <U8g2lib.h>
#include <Wire.h>
#include <Fsm.h>
#include <Preferences.h>  // Replace EEPROM with Preferences
#include <ThreeWire.h>    // Required for DS1302
#include <RtcDS1302.h>    // DS1302 RTC library

U8G2_SSD1306_128X64_NONAME_F_HW_I2C
  u8g2(U8G2_R0);

int displayWidth, displayHeight;
int HMiddle, VMiddle;

const int plusButtonPin = 7;    // GPIO7 (D7)
const int minusButtonPin = 8;   // GPIO8 (D8)
const int modeButtonPin = 9;    // GPIO9 (D9)
const int selectButtonPin = 4;  // GPIO4 (D3)

const int RTC_CLK = 2;  // GPIO2 (D1)
const int RTC_DAT = 1;  // GPIO1 (D0)
const int RTC_RST = 3;  // GPIO3 (D2)

ThreeWire rtcWire(RTC_DAT, RTC_CLK, RTC_RST);
RtcDS1302<ThreeWire> rtc(rtcWire);

unsigned long tideSeconds = 0;
const unsigned long tidePeriod = 44714;

struct DateTime {
  int year;
  int month;
  int day;
  int hour;
  int minute;
  int second;
  
  time_t unixtime() {
    struct tm timeinfo;
    timeinfo.tm_year = year - 1900;
    timeinfo.tm_mon = month - 1;
    timeinfo.tm_mday = day;
    timeinfo.tm_hour = hour;
    timeinfo.tm_min = minute;
    timeinfo.tm_sec = second;
    return mktime(&timeinfo);
  }
};

DateTime current;
DateTime highTideRef;
int year, month, day, hour, minute;

Preferences preferences;
const char* preferencesNamespace = "tideclock";

const char* keyYear = "year";
const char* keyMonth = "month";
const char* keyDay = "day";
const char* keyHour = "hour";
const char* keyMinute = "minute";

enum
{
  selYear, selMonth, selDay,
  selHour, selMinute
};
int selected;

bool plusPressed = false,
     minusPressed = false,
     buttonPressed = false;
volatile bool modePressed = false,
              selectPressed = false;

class stopWatch
{
  unsigned long previousTime, currentTime;
  public :
  unsigned long elapsed;
  void init();
  void now();
  stopWatch();  
};

void stopWatch::init()
{
  currentTime = millis();
  previousTime = currentTime;
}

void stopWatch::now()
{
  currentTime = millis();
  if (currentTime < previousTime)
    elapsed = 0xFFFFFFFFul - previousTime +
              currentTime;
  else 
    elapsed = currentTime - previousTime;
}

stopWatch::stopWatch()
{
  currentTime = millis();
  previousTime = currentTime;
}


void IRAM_ATTR interruptRoutineReadMode(void)
{
  static unsigned long last_interrupt_time = 0;
  unsigned long interrupt_time = millis();
  
  if (interrupt_time - last_interrupt_time > 200) {
    modePressed = true;
  }
  last_interrupt_time = interrupt_time;
}

void IRAM_ATTR interruptRoutineReadSelect(void)
{
  static unsigned long last_interrupt_time = 0;
  unsigned long interrupt_time = millis();
  
  if (interrupt_time - last_interrupt_time > 200) {
    selectPressed = true;
  }
  last_interrupt_time = interrupt_time;
}

void buttonsManagement(void)
{  
  const int debounce = 20;
  const int repeatPeriod = 300;
  const int beginRepeatTime = 1000;
  static stopWatch plusButtonStopWatch,
                   minusButtonStopWatch;
  static stopWatch plusRepeatStopWatch,
                   minusRepeatStopWatch;
  int plusButton, minusButton;
  static int nbPlusButton = 0,
             nbMinusButton = 0;

  plusButton = digitalRead(plusButtonPin);
  minusButton = digitalRead(minusButtonPin);

  if(plusButton == HIGH)
  {
    plusButtonStopWatch.init();
    nbPlusButton = 0;
  }
  else
  {
    plusButtonStopWatch.now();
    switch(nbPlusButton)
    {
      case 0 :
        if(plusButtonStopWatch.elapsed >
             debounce)
        {
          plusPressed = true;
          buttonPressed = true;
          nbPlusButton = 1;
        }
        break;
      case 1 :
        if(plusButtonStopWatch.elapsed >
             beginRepeatTime)
        {
          plusPressed = true;
          nbPlusButton = 2;
          plusRepeatStopWatch.init();
        }
        break;
      default :
        plusRepeatStopWatch.now();
        if(plusRepeatStopWatch.elapsed >
             repeatPeriod)
        {
          plusPressed = true;
          plusRepeatStopWatch.init();
        }
        break;
    }    
  }
    
  if(minusButton == HIGH)
  {
    minusButtonStopWatch.init();
    nbMinusButton = 0;
  }
  else
  {
    minusButtonStopWatch.now();
    switch(nbMinusButton)
    {
      case 0 :
        if(minusButtonStopWatch.elapsed >
             debounce)
        {
          minusPressed = true;
          buttonPressed = true;
          nbMinusButton = 1;
        }
        break;
      case 1 :
        if(minusButtonStopWatch.elapsed >
             beginRepeatTime)
        {
          minusPressed = true;
          nbMinusButton = 2;
          minusRepeatStopWatch.init();
        }
        break;
      default :
        minusRepeatStopWatch.now();
        if(minusRepeatStopWatch.elapsed >
             repeatPeriod)
        {
          minusPressed = true;
          minusRepeatStopWatch.init();
        }
        break;
    }    
  } 
}

void backgroundDisplay(void)
{
  float angle, arrowAngle;
  float radius;
  int leftRight;
  
  u8g2.drawDisc(HMiddle, VMiddle, 1);

  radius = min(displayWidth, displayHeight)/2-1;
  for(int i = 0; i < 12; i++)
  {
    angle = PI/6*i;
    u8g2.drawLine(HMiddle+radius*sin(angle),
                VMiddle-radius*cos(angle),
                HMiddle+(radius-4)*sin(angle),
                VMiddle-(radius-4)*cos(angle));
  }

  radius = min(displayWidth, displayHeight)*0.24;
  if(tideSeconds > tidePeriod/2)
    leftRight = 1;
  else
    leftRight = -1;
  for(int i = -10; i <= 10; i++)
  {
    u8g2.drawPixel(HMiddle+
         radius*sin(leftRight*PI/2+i*PI/80),
               VMiddle-
         radius*cos(leftRight*PI/2+i*PI/80));
  }
  arrowAngle = leftRight*PI/2+PI/8;
  u8g2.drawLine(HMiddle+radius*sin(arrowAngle),
                VMiddle-radius*cos(arrowAngle),
                HMiddle+radius*sin(arrowAngle)+
                  leftRight*4,
                VMiddle-radius*cos(arrowAngle)-
                  leftRight*2);
  u8g2.drawLine(HMiddle+radius*sin(arrowAngle),
                VMiddle-radius*cos(arrowAngle),
                HMiddle+radius*sin(arrowAngle)-
                  leftRight*2,
                VMiddle-radius*cos(arrowAngle)-
                  leftRight*3);

  u8g2.setFont(u8g2_font_5x7_mf);
  u8g2.setCursor(HMiddle-
                 u8g2.getStrWidth("high")/2,
                 15);
  u8g2.print("high");
  u8g2.setCursor(HMiddle-
                 u8g2.getStrWidth("low")/2,
                 displayHeight-9);
  u8g2.print("low");
}

void handDisplay(void)
{
  float handAngle;
  int handLength = min(HMiddle, VMiddle)-8;

  handAngle = 2*PI*tideSeconds/tidePeriod;
  u8g2.drawCircle(HMiddle+sin(handAngle)*6,
                VMiddle-cos(handAngle)*6, 4);
  u8g2.drawCircle(HMiddle+sin(handAngle)*13,
                VMiddle-cos(handAngle)*13, 2);
  u8g2.drawLine(HMiddle+sin(handAngle)*16,
            VMiddle-cos(handAngle)*16,
            HMiddle+sin(handAngle)*handLength,
            VMiddle-cos(handAngle)*handLength);
}

void updateCurrentTime()
{
  RtcDateTime now = rtc.GetDateTime();
  
  current.year = now.Year();
  current.month = now.Month();
  current.day = now.Day();
  current.hour = now.Hour();
  current.minute = now.Minute();
  current.second = now.Second();
}

void tideClockDisplay(void)
{
  updateCurrentTime();
  tideSeconds = (current.unixtime() - highTideRef.unixtime()) % tidePeriod;
  u8g2.clearBuffer();
  backgroundDisplay();
  handDisplay();
  u8g2.sendBuffer();
  Serial.println(tideSeconds);
}

void dayTideDisplay(void)
{
  updateCurrentTime();
  DateTime currentDay;
  currentDay.year = current.year;
  currentDay.month = current.month;
  currentDay.day = current.day;
  currentDay.hour = 0;
  currentDay.minute = 0;
  currentDay.second = 0;

  int rdDisplayWidth = 24*(displayWidth/24);
  int offs = (displayWidth-rdDisplayWidth)/2;

  u8g2.clearBuffer();
  for(int i = 0; i < rdDisplayWidth; i++)
  {
    DateTime tempTime;
    tempTime.year = currentDay.year;
    tempTime.month = currentDay.month;
    tempTime.day = currentDay.day;
    
    long secondsInDay = (long)i * 86400 / rdDisplayWidth;
    tempTime.hour = secondsInDay / 3600;
    tempTime.minute = (secondsInDay % 3600) / 60;
    tempTime.second = secondsInDay % 60;
    
    tideSeconds = (tempTime.unixtime() - highTideRef.unixtime()) % tidePeriod;
    
    u8g2.drawPixel(i+offs, 
        (1-cos(2*PI*tideSeconds/tidePeriod)) * (displayHeight-15)/2);
  }

  int x = ((long)rdDisplayWidth * ((current.hour*60 + current.minute)))/1440 + offs;
  for(int i = 0; i < displayHeight-15; i++)
    u8g2.drawPixel(x, i);
    
  u8g2.setFont(u8g2_font_5x7_mf);
  u8g2.setCursor(rdDisplayWidth/6-
                 u8g2.getStrWidth("4h")/2+
                   offs,
                 displayHeight);
  u8g2.print("4h");
  u8g2.setCursor(rdDisplayWidth/2-
                 u8g2.getStrWidth("12h")/2+
                   offs,
                 displayHeight);
  u8g2.print("12h");
  u8g2.setCursor(rdDisplayWidth*5/6-
                 u8g2.getStrWidth("20h")/2+
                   offs,
                 displayHeight);
  u8g2.print("20h");
  for(int i = 0; i < 24; i++)
    u8g2. drawLine(i*rdDisplayWidth/24+offs,
                   displayHeight-9,
                   i*rdDisplayWidth/24+offs,
                   displayHeight-11);
  for(int i = 4; i < 24; i+=8)
    u8g2.drawPixel(i*rdDisplayWidth/24+offs,
                   displayHeight-12);
  
  u8g2.sendBuffer();
}

void myDrawDisc(int xCenter, int yCenter, int R)
{
  for(int x = 0; x < displayWidth; x++)
    for(int y = 0; y < displayHeight; y++)
      if(((long)x-(long)xCenter)*
         ((long)x-(long)xCenter)+
         ((long)y-(long)yCenter)*
         ((long)y-(long)yCenter)<=
         (long)R*(long)R)
         u8g2.drawPixel(x, y);
}

void moonDisplay()
{
  DateTime orgNewMoon;
  orgNewMoon.year = 2000;
  orgNewMoon.month = 1;
  orgNewMoon.day = 6;
  orgNewMoon.hour = 18;
  orgNewMoon.minute = 14;
  orgNewMoon.second = 0;
  
  const unsigned long moonPeriod = 2551443;
  unsigned long moonSeconds, moonPixelsDelay;
  int moonRadius = min(displayWidth, displayHeight)/2-2;
  int shadowRadius;
  int shadowDistance; 

  updateCurrentTime();
  moonSeconds = (current.unixtime() - orgNewMoon.unixtime()) % moonPeriod;
  moonPixelsDelay = 4*moonRadius*moonSeconds / moonPeriod;
  u8g2.clearBuffer();

  if(moonPixelsDelay <= moonRadius)
  {
    u8g2.setDrawColor(1);
    shadowDistance = moonRadius - moonPixelsDelay;
    shadowRadius = moonRadius / sin(PI-2*atan2(moonRadius, shadowDistance));
    u8g2.drawDisc(HMiddle, VMiddle, moonRadius);
    u8g2.setDrawColor(0);
    if(shadowDistance > 0)
      myDrawDisc(HMiddle+shadowDistance - shadowRadius, VMiddle, shadowRadius);
    else
      u8g2.drawBox(0, 0, displayWidth/2, displayHeight); 
  }
  else if(moonPixelsDelay <= 2*moonRadius)
  {
    u8g2.setDrawColor(1);
    shadowDistance = moonPixelsDelay - moonRadius;
    shadowRadius = moonRadius / sin(PI-2*atan2(moonRadius, shadowDistance));
    if(shadowDistance > 0)
    {
      myDrawDisc(HMiddle-shadowDistance + shadowRadius, VMiddle, shadowRadius);
      u8g2.setDrawColor(0);
      for(int x = 0; x < displayWidth; x++)
        for(int y = 0; y < displayHeight; y++)
          if((x-HMiddle)(x-HMiddle) + (y-VMiddle)(y-VMiddle) > moonRadius*moonRadius)
            u8g2.drawPixel(x,y);     
    }
    else
      u8g2.drawDisc(HMiddle, VMiddle, moonRadius, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_LOWER_RIGHT); 
  }
  else if(moonPixelsDelay <= 3*moonRadius)
  {
    u8g2.setDrawColor(1);
    shadowDistance = 3*moonRadius - moonPixelsDelay;
    shadowRadius = moonRadius / sin(PI-2*atan2(moonRadius, shadowDistance));
    if(shadowDistance > 0)
    {
      myDrawDisc(HMiddle+shadowDistance - shadowRadius, VMiddle, shadowRadius);
      u8g2.setDrawColor(0);
      for(int x = 0; x < displayWidth; x++)
        for(int y = 0; y < displayHeight; y++)
          if((x-HMiddle)(x-HMiddle) + (y-VMiddle)(y-VMiddle) > moonRadius*moonRadius)
            u8g2.drawPixel(x,y);
    }
    else
      u8g2.drawDisc(HMiddle, VMiddle, moonRadius, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_LOWER_LEFT);
  }
  else
  {
    u8g2.setDrawColor(1);
    shadowDistance = moonPixelsDelay - 3*moonRadius;
    shadowRadius = moonRadius / sin(PI-2*atan2(moonRadius, shadowDistance));
    u8g2.drawDisc(HMiddle, VMiddle, moonRadius);
    u8g2.setDrawColor(0);
    if(shadowDistance > 0)
      myDrawDisc(HMiddle-shadowDistance + shadowRadius, VMiddle, shadowRadius);
    else
      u8g2.drawBox(HMiddle, 0, displayWidth/2, displayHeight); 
  }
  u8g2.setDrawColor(1);
  u8g2.drawCircle(HMiddle, VMiddle, moonRadius);
  u8g2.sendBuffer();                          
}

void dateTimeAdjustDisplay(void)
{  
  u8g2.setFont(u8g2_font_9x15_mf);
  u8g2.setCursor(
  (displayWidth-u8g2.getStrWidth
                ("2021/07/26"))/2, 37);
  u8g2.setDrawColor(1);
  if(selected == selYear) u8g2.setDrawColor(0);
  u8g2.print(year);
  u8g2.setDrawColor(1);
  u8g2.print("/");
  if(selected == selMonth) u8g2.setDrawColor(0);
  if(month < 10) u8g2.print("0");
  u8g2.print(month);
  u8g2.setDrawColor(1);
  u8g2.print("/");
  if(selected == selDay) u8g2.setDrawColor(0);
  if(day < 10) u8g2.print("0");
  u8g2.print(day);
  u8g2.setDrawColor(1);
  u8g2.setCursor(
    (displayWidth-u8g2.getStrWidth
                  ("08:39"))/2, 60);
  if(selected == selHour) u8g2.setDrawColor(0);
  if(hour < 10) u8g2.print("0");
  u8g2.print(hour);
  u8g2.setDrawColor(1);
  u8g2.print(":");
  if(selected == selMinute) u8g2.setDrawColor(0);
  if(minute < 10) u8g2.print("0");
  u8g2.print(minute);
  u8g2.setDrawColor(1);
}

void currentTimeDisplay(void)
{
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x13_mf);
  u8g2.setCursor(
    (displayWidth-u8g2.getStrWidth
                  ("Current time"))/2, 13);
  u8g2.print("Current time");
  dateTimeAdjustDisplay();
  u8g2.sendBuffer();  
}

void highTideRefDisplay(void)
{
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x13_mf);
  u8g2.setCursor(
    (displayWidth-u8g2.getStrWidth
                  ("Ref. high tide"))/2, 13);
  u8g2.print("Ref. high tide");
  dateTimeAdjustDisplay();
  u8g2.sendBuffer();  
}

void dateTimeAdjust(void)
{
  int numberOfDays;

  buttonsManagement();
  switch(selected)
  {
    case selYear :
      if(plusPressed && year < 2100)
        year++;
      if(minusPressed && year > 2000)
        year--;
      break;

    case selMonth :
      if(plusPressed)
      {
        month++;
        if(month > 12) month = 1;
      }
      if(minusPressed)
      {
        month--;
        if(month < 1) month = 12;
      }
      if(plusPressed || minusPressed)
      {
        if ((month == 4 || month == 6 ||
             month == 9 || month == 11) &&
             day == 31)
          day = 30;
        if (month == 2 && day > 28)
          day = 28;
      }      
      break;

    case selDay :
      numberOfDays = 31;
      if(plusPressed) day++;
      if(minusPressed) day--;
      if(plusPressed || minusPressed)
      {
        if (month == 4 || month == 6 ||
            month == 9 || month == 11)
          numberOfDays = 30;
        if (month == 2)
          if (year%4 != 0 ||
              (year%100 == 0 && year%400 != 0))
            numberOfDays = 28;
          else
            numberOfDays = 29;
        if(day < 1) day = numberOfDays;
        if(day > numberOfDays) day = 1;
      }
      break;

    case selHour :
      if(plusPressed) ++hour %= 24;
      if(minusPressed)
        if(hour > 0) hour--;
        else hour = 23;
      break;

    case selMinute :
      if(plusPressed) ++minute %= 60;
      if(minusPressed)
        if(minute > 0) minute--;
        else minute = 59;
      break;
  }
  plusPressed = false;
  minusPressed = false;
}

void currentTimeSetEnter(void)
{
  selected = selYear;
  updateCurrentTime();
  year = current.year;
  month = current.month;
  day = current.day;
  hour = current.hour;
  minute = current.minute;
  currentTimeDisplay();
  buttonPressed = false;
}

void currentTimeSet(void)
{
  dateTimeAdjust();
  currentTimeDisplay();  
}

void currentTimeSetExit(void)
{

  if(buttonPressed) {
    RtcDateTime newTime = RtcDateTime(year, month, day, hour, minute, 0);
    rtc.SetDateTime(newTime);
  }
}

void highTideRefSetEnter(void)
{
  selected = selYear;
  year = highTideRef.year;
  month = highTideRef.month;
  day = highTideRef.day;
  hour = highTideRef.hour;
  minute = highTideRef.minute;
  highTideRefDisplay();
}

void highTideRefSet(void)
{
  dateTimeAdjust();
  highTideRefDisplay();
}

void highTideRefSetExit(void)
{
  highTideRef.year = year;
  highTideRef.month = month;
  highTideRef.day = day;
  highTideRef.hour = hour;
  highTideRef.minute = minute;
  highTideRef.second = 0;

  preferences.putUInt(keyYear, year);
  preferences.putUInt(keyMonth, month);
  preferences.putUInt(keyDay, day);
  preferences.putUInt(keyHour, hour);
  preferences.putUInt(keyMinute, minute);
}

void readPreferences(void)
{
  preferences.begin(preferencesNamespace, false);
  bool validData = preferences.getBool("initialized", false);
  
  if(validData) {
    highTideRef.year = preferences.getUInt(keyYear, 2021);
    highTideRef.month = preferences.getUInt(keyMonth, 7);
    highTideRef.day = preferences.getUInt(keyDay, 26);
    highTideRef.hour = preferences.getUInt(keyHour, 8);
    highTideRef.minute = preferences.getUInt(keyMinute, 39);
    highTideRef.second = 0;
  } else {
    preferences.putBool("initialized", true);
    highTideRef.year = 2021;
    highTideRef.month = 7;
    highTideRef.day = 26;
    highTideRef.hour = 8;
    highTideRef.minute = 39;
    highTideRef.second = 0;
    
    preferences.putUInt(keyYear, highTideRef.year);
    preferences.putUInt(keyMonth, highTideRef.month);
    preferences.putUInt(keyDay, highTideRef.day);
    preferences.putUInt(keyHour, highTideRef.hour);
    preferences.putUInt(keyMinute, highTideRef.minute);
  }
}


State tideClockDisplayState(&tideClockDisplay, NULL, NULL);
State dayTideDisplayState(&dayTideDisplay, NULL, NULL);
State moonDisplayState(&moonDisplay, NULL, NULL);
State currentTimeSetState(&currentTimeSetEnter, &currentTimeSet, &currentTimeSetExit);
State higtTideRefSetState(&highTideRefSetEnter, &highTideRefSet, &highTideRefSetExit);
Fsm modeFsm(&tideClockDisplayState);

void setTransitions(void)
{
  modeFsm.add_transition(
               &tideClockDisplayState,
               &dayTideDisplayState,
               1, NULL);
#ifdef moonDisplayActive
  modeFsm.add_transition(
               &dayTideDisplayState,
               &moonDisplayState,
               1, NULL);
  modeFsm.add_transition(
               &moonDisplayState,
               &currentTimeSetState,
               1, NULL);
#else
  modeFsm.add_transition(
               &dayTideDisplayState,
               &currentTimeSetState,
               1, NULL);
#endif
  modeFsm.add_transition(
               &currentTimeSetState,
               &higtTideRefSetState,
               1, NULL);
  modeFsm.add_transition(
               &higtTideRefSetState,
               &tideClockDisplayState,
               1, NULL);


  modeFsm.add_timed_transition(
               &tideClockDisplayState,
               &tideClockDisplayState,
               10000,
               NULL);
  modeFsm.add_timed_transition(
               &dayTideDisplayState,
               &dayTideDisplayState,
               10000,
               NULL);
  modeFsm.add_timed_transition(
               &moonDisplayState,
               &moonDisplayState,
               10000,
               NULL);
}

void setup()
{
  
  Serial.begin(115200);
  Serial.println("XIAO ESP32-S3 Tide Clock with DS1302 Starting");
  
  
  Wire.begin();  
  u8g2.begin();
  displayWidth = u8g2.getDisplayWidth();
  displayHeight = u8g2.getDisplayHeight();
  HMiddle = displayWidth/2;
  VMiddle = displayHeight/2;
   
  rtc.Begin();
  
  if (!rtc.IsDateTimeValid()) {
    Serial.println("RTC not running! Setting to current time.");
    
    RtcDateTime currentTime(2025, 8, 9, 16, 7, 46);
    rtc.SetDateTime(currentTime);
  }
  
  if (rtc.GetIsWriteProtected()) {
    Serial.println("RTC is write protected, removing protection");
    rtc.SetIsWriteProtected(false);
  }
  
  if (!rtc.GetIsRunning()) {
    Serial.println("RTC not running, starting now");
    rtc.SetIsRunning(true);
  }
  
  readPreferences();
  
  pinMode(plusButtonPin, INPUT_PULLUP);
  pinMode(minusButtonPin, INPUT_PULLUP);
  pinMode(modeButtonPin, INPUT_PULLUP);
  pinMode(selectButtonPin, INPUT_PULLUP);
  
  attachInterrupt(modeButtonPin, interruptRoutineReadMode, FALLING);
  attachInterrupt(selectButtonPin, interruptRoutineReadSelect, FALLING);
  
  if(digitalRead(modeButtonPin) == LOW && digitalRead(selectButtonPin) == LOW) {
    preferences.clear();
    Serial.println("Preferences cleared!");
    readPreferences(); 
  }
  
  setTransitions();
  
  RtcDateTime now = rtc.GetDateTime();
  char datestring[20];
  snprintf_P(datestring, 
            sizeof(datestring),
            PSTR("%04u/%02u/%02u %02u:%02u:%02u"),
            now.Year(),
            now.Month(),
            now.Day(),
            now.Hour(),
            now.Minute(),
            now.Second());
  Serial.print("RTC Date/Time: ");
  Serial.println(datestring);
  
  Serial.println("Tide clock setup completed");
}

void loop()
{
  int event = 0;
  if(modePressed) {
    event = 1;
    modePressed = false;
  }
  
  if(selectPressed) {
    ++selected %= 5;
    selectPressed = false; 
  }
  
  modeFsm.run_machine();
  modeFsm.trigger(event);
  
  delay(10);
}