/**************** 头文件 ****************/
#include <Arduino.h>
/**************** 各模块相关信息 ****************/
/******* 指示灯模块 ********/
#define LED 48 
#define LED0 4
#define LED1 5
#define LED2 6
#define LED3 7
/******* 按键模块 ********/
#define KEY0 8 
#define KEY1 9
#define KEY2 10
#define KEY3 11
#define KEY_NUM             4    // 按键数量
#define KEY_DEBOUNCE_TIME   50   // 按键去抖动时间
/******* 硬件 SPI 引脚定义 ********/
#define OLED_CLK 12
#define OLED_MOSI 13
#define OLED_CS 14
#define OLED_RESET 15 
#define OLED_DC 16
/******* LM75引脚定义 ********/
#define LM75_SCL 17
#define LM75_SDA 18
/******* 蜂鸣器控制引脚定义 ********/
#define BEEP 2 // 高电平驱动
/**************** 各个库的相关定义 ****************/
#include <ESP8266_Seniverse.h>

/**************** 1.电灯科技 ****************/
#define BLINKER_WIFI
#include <Blinker.h> 
//网络配置
char auth[] = "01e0e8f3a22a";                               
char ssid[] = "HONOR 90 GT";
char pswd[] = "qwer1234";

// 新建组件对象
BlinkerNumber Number1("num-abc");
BlinkerButton ButtonOn("btn-on");
BlinkerButton ButtonOff("btn-off");
BlinkerNumber Number_Temp("num-temp");
BlinkerNumber Number_drawTemp("cha-temp");

/**************** 2.LM75 ****************/
#include <Temperature_LM75_Derived.h>
// define LM75 object
Generic_LM75 temperature;
int counter = 0;

/****** 3.WIFI 库 *******/
#include <WiFi.h> 

/****** 4.天气 *******/
String reqUserKey = "SpzCPsi3T6nXO8N3s";   // 私钥
String reqLocation = "Chengdu";            // 城市
String reqUnit = "c";                      // 摄氏/华氏

/****** 5.NTPClient 模块 *******/
#include <NTPClient.h>
#include <WiFiUdp.h>
#define NTP "cn.pool.ntp.org"
const int utcOffset = 8; // 东八区
WiFiUDP ntpUDP;
NTPClient timeClient( ntpUDP, NTP, utcOffset*3600 );

/****** 5.1 Calendar 模块 *******/
#include <time.h> 
String week = ""; // 定义字符串变量 week，存放星期信息 
time_t t; // 定义 time_t 类型变量，存放时间戳
struct tm *p; // 定义 tm 类型变量，存放分解后的时间信息

/******* 6.U8G2 模块 ********/
#include <SPI.h>
#include <U8g2lib.h>
// 创建新的显示对象 u8g2，使用默认的 SPI 引脚
U8G2_SSD1306_128X64_NONAME_F_4W_HW_SPI u8g2(U8G2_R0, /* cs=*/ 
OLED_CS, /* dc=*/OLED_DC, /* reset=*/OLED_RESET);

/**************** 通用变量定义 ****************/

WeatherNow weatherNow;                         //天气
Forecast forecast;                             //降雨
float rain;                                    //降雨信息

bool timeSynced = false;
bool weatherInitialized = false;
unsigned long lastWeatherUpdate = 0;

//LED数组
uint8_t LED_PIN[4]={LED0,LED1,LED2,LED3};
//按键数组
uint8_t KEY_Pins[KEY_NUM] ={ KEY0, KEY1, KEY2, KEY3 };

// 按键状态机定义
typedef enum
{
	KEY_UP   = 0,      // 按键抬起状态
	KEY_DEBOUNCE,      // 按键消抖状态
	KEY_WAIT_RELEASE   // 按键等待释放状态
}KEY_STATE;
// 每个按键的状态，初值为按键抬起状态
KEY_STATE KeyStates[KEY_NUM]     = { KEY_UP };  
// 每个按键有效标志，false：无效；true：有效
volatile bool KeyFlags[KEY_NUM]  = { false  };  
// 增加去抖辅助变量（基于时间的去抖）
unsigned long KeyLastChange[KEY_NUM] = {0};
int KeyStableLevel[KEY_NUM] = { HIGH, HIGH, HIGH, HIGH };
// 非阻塞延时时间变量
unsigned long StateTime = 0; 
const long interval = 1; // 时间基准 1ms
unsigned long currentTime = 0;

// 温度上传app执行周期
#define   TEMP_CYCLE  10
// 温度上传app计数器
uint32_t  countTemp  = 0;
//年月日获取+心知天气执行周期与计数器
#define   WEATHER_UPDATE_CYCLE  1800000  // 30分钟更新一次天气
uint32_t  countWeather  = 0;

float temp = 0;     //温度变量
uint8_t a=0;        //进度条变量
uint8_t X=7;        //时钟XX轴
uint8_t Y=15;       //时钟Y轴
uint8_t State=0;    //桌面 0：无闹钟页面 1：闹钟设定页面 2
uint8_t H=00;       //闹钟时
uint8_t Min=00;     //闹钟分
uint8_t S=00;       //闹钟秒
uint8_t T_Unit=0;   //变量，设定闹钟选择不同单位
uint8_t Frame=0;    //闹钟设定框选所在设定值

/**************** 内部函数声明 ****************/
void KeysScan(void);                            //按钮扫描
void drawFrame(uint8_t frame);                  //闹钟设定框选绘制
void dataRead(const String & data);             //电灯科技如果未绑定的组件被触发，则会执行其中内容
void buttonOn_callback(const String & state);   //电灯科技按钮开
void buttonOff_callback(const String & state);  //电灯科技按钮关
void dataStorage();                             //温度数据
bool connectWiFi();                             //WiFi连接函数
bool smartConfigWiFi();                         //SmartConfig配网函数
void reinitializeWeatherAPI();                  //重新初始化天气API
void updateWeatherData();                       //更新天气数据
void displayMainScreen();                       //显示主界面
void displayAlarmSettingScreen();               //显示闹钟设置界面
void displayMainWithAlarmScreen();              //显示带闹钟的主界面
String getWeekdayChinese(int weekday);          //获取中文星期

/**************** 初始化程序 ****************/
void setup() 
{
 /******* 常用外设初始化 *******/ 
 /* 1.LED */
 for(int i=0;i<4;i++)
{
  pinMode(LED_PIN[i] , OUTPUT);
}
  pinMode(LED , OUTPUT);
 /* 2.KEY */ 
 for(int i=0;i<4;i++)
{
  pinMode(KEY_Pins[i] , INPUT);
}
 /* 3. LM75 初始化 */
 Wire.begin(LM75_SDA, LM75_SCL); // 默认地址为 0x48
 /* 4. U8G2 */ 
 SPI.begin(OLED_CLK,-1,OLED_MOSI,OLED_CS);
 u8g2.begin();
 u8g2.enableUTF8Print(); // 启用 UTF8 字集
 u8g2.setFontPosTop(); // 设置字体起始坐标为左上角 
 
 /* 5. WIFI连接 */
 bool wifiConnected = false;
 
 // 首先尝试固定WiFi连接
 wifiConnected = connectWiFi();
 
 // 如果固定WiFi连接失败，尝试SmartConfig
 if (!wifiConnected)
  {
   u8g2.clearBuffer(); 
   u8g2.setFont(u8g2_font_wqy12_t_gb2312);
   u8g2.setCursor(15,15);
   u8g2.println("固定WiFi连接失败");
   u8g2.setCursor(15,30);
   u8g2.println("启动SmartConfig");
   u8g2.sendBuffer();
   delay(2000);
   
   wifiConnected = smartConfigWiFi();
  }
 
 // 如果两种方式都失败，显示错误
 if (!wifiConnected) {
   u8g2.clearBuffer(); 
   u8g2.setFont(u8g2_font_wqy12_t_gb2312);
   u8g2.setCursor(15,15);
   u8g2.println("WiFi连接失败");
   u8g2.setCursor(15,30);
   u8g2.println("请检查网络");
   u8g2.sendBuffer();
   while(1) { delay(1000); } // 停止执行
 }
 
 // WiFi连接成功，显示进度条
 u8g2.clearBuffer(); 
 u8g2.setFont(u8g2_font_wqy12_t_gb2312);
 u8g2.setCursor(15,15);
 u8g2.println("2024050909009");
 u8g2.setCursor(15,28);
 u8g2.println("郭毅忠");
 u8g2.setFont(u8g2_font_wqy16_t_gb2312);
 u8g2.setCursor(55,42);
 u8g2.printf("%d%%",100);
 u8g2.drawBox(7,58,150,10);   
 u8g2.sendBuffer();
 
 /* 6. NTP */
 timeClient.begin();
 timeClient.forceUpdate();
 timeSynced = true;
 
 /* 7. Blinker */ 
 Blinker.begin(auth, ssid, pswd);
 Blinker.attachData(dataRead);
 ButtonOn.attach(buttonOn_callback);
 ButtonOff.attach(buttonOff_callback);
 
/******** 初始操作 ***********/ 
u8g2.clearBuffer();                                   //OLED清屏
weatherNow.config(reqUserKey, reqLocation, reqUnit);  //心知天气获取参数
weatherInitialized = true;
updateWeatherData();                                  //立即更新天气数据
}

/**************** WiFi连接函数 ****************/
bool connectWiFi() {
  Serial.println("尝试连接固定WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pswd);
  
  unsigned long startTime = millis();
  const unsigned long timeout = 15000; // 15秒超时
  
  while (WiFi.status() != WL_CONNECTED && (millis() - startTime) < timeout) {
    delay(500);
    Serial.print(".");
    
    // 显示连接进度
    if(a>10) { a=0; }
    u8g2.clearBuffer(); 
    u8g2.setFont(u8g2_font_wqy12_t_gb2312);
    u8g2.setCursor(15,15);
    u8g2.println("2024050909009");
    u8g2.setCursor(15,28);
    u8g2.println("郭毅忠");
    u8g2.setFont(u8g2_font_wqy16_t_gb2312);
    u8g2.setCursor(57,42);
    u8g2.printf("%d%%",10*a);
    u8g2.drawBox(4,58,12*a,10);   
    u8g2.sendBuffer();
    a++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi连接成功!");
    Serial.print("IP地址: ");
    Serial.println(WiFi.localIP());
    
    // 初始化时间客户端
    timeClient.begin();
    if (timeClient.forceUpdate()) {
      timeSynced = true;
      Serial.println("初始时间同步成功");
    }
    
    // 初始化天气API
    reinitializeWeatherAPI();
    updateWeatherData();
    
    return true;
  } else {
    Serial.println("\nWiFi连接失败!");
    return false;
  }
}

void reinitializeWeatherAPI() {
  // 重新配置天气API参数
  weatherNow.config(reqUserKey, reqLocation, reqUnit);
  forecast.config(reqUserKey, reqLocation, reqUnit);
  weatherInitialized = true;
  
  Serial.println("天气API配置已更新");
  Serial.print("位置: ");
  Serial.println(reqLocation);
  Serial.print("单位: ");
  Serial.println(reqUnit);
}

void updateWeatherData() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi未连接,无法更新天气");
    return;
  }
  
  Serial.println("正在更新天气数据...");
  
  // 更新实时天气
  bool weatherSuccess = weatherNow.update();
  if (weatherSuccess) {
    Serial.print("实时天气更新成功: ");
    Serial.println(weatherNow.getWeatherText());
  } else {
    Serial.println("实时天气更新失败");
  }
  
  lastWeatherUpdate = millis();
}

/**************** SmartConfig配网函数 ****************/
bool smartConfigWiFi() {
  Serial.println("启动SmartConfig配网...");
  WiFi.mode(WIFI_AP_STA);
  WiFi.beginSmartConfig();
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(0,10);
  u8g2.println("SmartConfig模式");
  u8g2.setCursor(0,25);
  u8g2.println("请使用EspTouch");
  u8g2.setCursor(0,40);
  u8g2.println("配置WiFi");
  u8g2.sendBuffer();
  
  unsigned long startTime = millis();
  const unsigned long timeout = 60000; // 60秒超时
  
  // 等待SmartConfig完成
  while (!WiFi.smartConfigDone() && (millis() - startTime) < timeout) {
    delay(500);
    Serial.print(".");
  }
  
  if (!WiFi.smartConfigDone()) {
    Serial.println("\nSmartConfig超时");
    return false;
  }
  
  Serial.println("\nSmartConfig接收成功!");
  
  // 等待WiFi连接
  startTime = millis();
  const unsigned long connectTimeout = 15000;
  
  u8g2.clearBuffer(); 
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(0,10);
  u8g2.println("接收到WiFi信息");
  u8g2.setCursor(0,25);
  u8g2.println("正在连接...");
  u8g2.sendBuffer();
  
  while (WiFi.status() != WL_CONNECTED && (millis() - startTime) < connectTimeout) {
    delay(500);
    Serial.print("*");
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi连接成功!");
    Serial.print("IP地址: ");
    Serial.println(WiFi.localIP());
    
    // 更新ssid和pswd为SmartConfig获取的值
    strncpy(ssid, WiFi.SSID().c_str(), sizeof(ssid));
    strncpy(pswd, WiFi.psk().c_str(), sizeof(pswd));
    
    // 重新初始化NTP客户端
    timeClient.begin();
    timeClient.forceUpdate();
    timeSynced = true;
    
    // 重新初始化天气API
    reinitializeWeatherAPI();
    updateWeatherData();

    return true;
  } else {
    Serial.println("\nWiFi连接失败");
    return false;
  }
}

/**************** 获取中文星期 ****************/
String getWeekdayChinese(int weekday) {
  switch(weekday) {
    case 0: return "周日";
    case 1: return "周一";
    case 2: return "周二";
    case 3: return "周三";
    case 4: return "周四";
    case 5: return "周五";
    case 6: return "周六";
    default: return "未知";
  }
}

/**************** 显示主界面 ****************/
void displayMainScreen() {
  // 显示闹钟信息在左上角
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(0, 0);
  u8g2.print("闹钟:关");
  
  // 显示日期在右上角
  if (timeSynced && p != nullptr) {
    u8g2.setFont(u8g2_font_wqy12_t_gb2312);
    u8g2.setCursor(75, 0);
    u8g2.printf("%d/%d %s", 1+p->tm_mon, p->tm_mday, getWeekdayChinese(p->tm_wday).c_str());
  }
  
  // 显示时间（居中）
  if (timeSynced) {
    u8g2.setFont(u8g2_font_logisoso24_tr);
    u8g2.setCursor(7, 15);
    u8g2.println(timeClient.getFormattedTime());
  } else {
    u8g2.setFont(u8g2_font_wqy12_t_gb2312);
    u8g2.setCursor(20, 25);
    u8g2.println("时间同步中...");
  }
  
  // 显示天气信息
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(0, 45);
  if (weatherInitialized) {
    String weatherText = weatherNow.getWeatherText();
    u8g2.print("天气:");
    u8g2.println(weatherText);
  } else {
    u8g2.println("天气:获取中");
  }
  
  // 显示温度
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(0, 55);
  u8g2.printf("温度:%.1f°C", temp);
}

/**************** 显示闹钟设置界面 ****************/
void displayAlarmSettingScreen() {
  // 显示日期在右上角
  if (timeSynced && p != nullptr) {
    u8g2.setFont(u8g2_font_wqy12_t_gb2312);
    u8g2.setCursor(75, 0);
    u8g2.printf("%d/%d %s", 1+p->tm_mon, p->tm_mday, getWeekdayChinese(p->tm_wday).c_str());
  }
  
  // 显示当前时间在小字
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(X, Y);
  u8g2.println(timeClient.getFormattedTime());
  
  // 显示标题
  u8g2.setCursor(1, 13);
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.print("闹钟时间设置");
  
  // 显示闹钟时间
  u8g2.setFont(u8g2_font_ncenB18_tr);
  u8g2.setCursor(0, 27);
  u8g2.printf("%02d:%02d:%02d", H, Min, S);
  
  // 显示当前设置的单位
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(1, 55);
  if(T_Unit == 0) {
    u8g2.println("设置:小时");
  } else if(T_Unit == 1) {
    u8g2.println("设置:分钟");
  } else if(T_Unit == 2) {
    u8g2.println("设置:秒钟");
  }
  
  drawFrame(Frame);
}

/**************** 显示带闹钟的主界面 ****************/
void displayMainWithAlarmScreen() {
  // 显示闹钟信息在左上角
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(0, 0);
  u8g2.printf("闹钟:%02d:%02d", H, Min);
  
  // 显示日期在右上角
  if (timeSynced && p != nullptr) {
    u8g2.setFont(u8g2_font_wqy12_t_gb2312);
    u8g2.setCursor(75, 0);
    u8g2.printf("%d/%d %s", 1+p->tm_mon, p->tm_mday, getWeekdayChinese(p->tm_wday).c_str());
  }
  
  // 显示时间
  if (timeSynced) {
    u8g2.setFont(u8g2_font_logisoso24_tr);
    u8g2.setCursor(7, 15);
    u8g2.println(timeClient.getFormattedTime());
  }
  
  // 显示天气信息
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(0, 45);
  if (weatherInitialized) {
    String weatherText = weatherNow.getWeatherText();
    u8g2.print("天气:");
    u8g2.println(weatherText);
  }
  
  // 显示温度
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(0, 55);
  u8g2.printf("%.1f°C", temp);
}

/**************** 后台程序 ****************/
void loop() 
{
  Blinker.run();
  currentTime = millis();
  KeysScan();
  
  if (currentTime - StateTime >= interval) 
  {
    StateTime = currentTime;
    temp = temperature.readTemperatureC();
    u8g2.clearBuffer(); 
    
    // 更新时间
    if (timeSynced) {
      t = timeClient.getEpochTime(); 
      p = gmtime(&t);
    }
    
    countTemp++;
    countWeather++;
    
    // 天气更新逻辑（每30分钟）
    if (countWeather >= (WEATHER_UPDATE_CYCLE / interval)) {
      if (weatherInitialized && WiFi.status() == WL_CONNECTED) {
        updateWeatherData();
      }
      countWeather = 0;
    }
    
    // 温度上传APP逻辑
    if(countTemp >= TEMP_CYCLE) {
      Number_Temp.print(temp);
      Blinker.attachDataStorage(dataStorage);
      countTemp = 0;
    }
    
    // 根据状态显示不同界面
    if(State == 0) {
      displayMainScreen();
    } else if(State == 1) {
      displayAlarmSettingScreen();
    } else if(State == 2) {
      displayMainWithAlarmScreen();
    }
    
    u8g2.sendBuffer();
    
    // 闹钟触发检查
    if(State == 2) {
      if(timeClient.getHours() == H && timeClient.getMinutes() == Min && timeClient.getSeconds() == S) {
        tone(BEEP, 1000, 5000);
        State = 0;
      }
    }
    
    // 按下key0，进入闹钟设定界面
    if(KeyFlags[0]) {
      digitalWrite(LED_PIN[0], !digitalRead(LED_PIN[0]));
      State = 1;
      X = 0;
      Y = 0;
      T_Unit = 0;
      KeyFlags[0] = false; 
    }
    
    // 闹钟设置界面的按键处理
    if(State == 1) {
      if(KeyFlags[3]) {
        digitalWrite(LED_PIN[3], !digitalRead(LED_PIN[3]));
        T_Unit++;
        if(T_Unit > 3) {
          T_Unit = 0;
        }
      }
      
      if(T_Unit >= 0) {     
        switch(T_Unit) {
          case 0:
            Frame = 1;
            if(KeyFlags[2]) {
              H++;
              if(H > 23) H = 0;
              digitalWrite(LED_PIN[2], !digitalRead(LED_PIN[2]));
            }
            if(KeyFlags[1]) {
              H--;
              if(H > 23) H = 0;
              digitalWrite(LED_PIN[1], !digitalRead(LED_PIN[1]));
            }
            if(KeyFlags[0]) {
              State = 0;
            }
            break;
          case 1:
            Frame = 2;
            if(KeyFlags[2]) {
              Min++;
              if(Min > 59) Min = 0;
              digitalWrite(LED_PIN[2], !digitalRead(LED_PIN[2]));
            }
            if(KeyFlags[1]) {
              Min--;
              if(Min > 59) Min = 0;
              digitalWrite(LED_PIN[1], !digitalRead(LED_PIN[1]));
            }
            if(KeyFlags[0]) {
              T_Unit--;
            }
            break;
          case 2:
            Frame = 3;
            if(KeyFlags[2]) {
              S++;
              if(S > 59) S = 0;
              digitalWrite(LED_PIN[2], !digitalRead(LED_PIN[2]));
            }
            if(KeyFlags[1]) {
              S--;
              if(S > 59) S = 0;
              digitalWrite(LED_PIN[1], !digitalRead(LED_PIN[1]));
            }
            if(KeyFlags[0]) {
              T_Unit--;
            }
            break;
          case 3:
            State = 2;
            for(int i = 0; i < 4; i++) {
              digitalWrite(LED_PIN[i], LOW);
            }
            break;
        }
      }
    }
    
    // 清除按键标志
    for(uint8_t i = 0; i < KEY_NUM; i++) {
      if(KeyFlags[i]) {
        KeyFlags[i] = false;
      }
    }
  }
}

void KeysScan(void)
{
unsigned long now = millis();
  for(uint8_t i = 0; i < KEY_NUM; i++)
  {
    int level = digitalRead(KEY_Pins[i]); // 低电平表示按下

    if (level != KeyStableLevel[i]) {
      // 状态发生变化，检查是否已经稳定超过去抖时间
      if ((now - KeyLastChange[i]) >= KEY_DEBOUNCE_TIME) {
        // 确认稳定变化
        KeyStableLevel[i] = level;
        KeyLastChange[i] = now;
        if (level == LOW) {
          // 按下稳定，标记一次按键事件并进入等待释放
          KeyFlags[i] = true;
          KeyStates[i] = KEY_WAIT_RELEASE;
        } else {
          // 释放稳定
          KeyStates[i] = KEY_UP;
        }
      }
      // else: 等待去抖时间完成
    } else {
      // 没有变化，更新时间戳以避免误判抖动起点
      KeyLastChange[i] = now;
      // 如果当前稳定为 LOW（保持按下），保持等待释放状态
      if (KeyStableLevel[i] == LOW) {
        KeyStates[i] = KEY_WAIT_RELEASE;
      } else {
        KeyStates[i] = KEY_UP;
      }
    }
  }
}  

//选框绘制
void drawFrame(uint8_t frame)
{
if(Frame==1)
  {  
  u8g2.drawFrame(0,25,28,26);
  }
if(Frame==2)
  {  
  u8g2.drawFrame(34,25,28,26);
  }
if(Frame==3)
  {  
  u8g2.drawFrame(68,25,28,26);
  }
}

// 如果未绑定的组件被触发，则会执行其中内容
void dataRead(const String & data)
  {
  BLINKER_LOG("Blinker readString: ", data);
  counter++;
  Number1.print(counter);
  }

void buttonOn_callback(const String & state)
  {
  BLINKER_LOG("get button state: ", state);
  digitalWrite(LED, LOW);
  }

void buttonOff_callback(const String & state)
  {
   BLINKER_LOG("get button state: ", state);
   digitalWrite(LED, HIGH);
   Serial.println(temperature.readTemperatureC());
  }

void dataStorage()
{
Blinker.dataStorage("cha-temp",temp);
}