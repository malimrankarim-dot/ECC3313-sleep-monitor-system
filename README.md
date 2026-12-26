# ECC3313-sleep-monitor-system
IoT monitoring system (ESP32 wristband and Arduino UNO R4 WiFi beside hub) for ECC3313 Embedded Systen Design, UPM 
# IoT Sleep Monitoring System

Course project for ECC3313 Embedded Systems Design, Universiti Putra Malaysia (Semester 1, 2026/2027).

A low-cost wellness monitor made of a wristband and a bedside hub. It measures heart rate, blood oxygen (SpO2), body movement, room temperature, humidity, light and noise, and shows a sleep report on a web dashboard. It is not a medical device.

## Hardware
- Wristband: ESP32, MAX30102 (heart rate, SpO2), MPU6050 (movement), 3.7 V Li-Po battery
- Bedside hub: Arduino UNO R4 WiFi, BME280, BH1750, sound sensor, OLED display, push button

## How it works
The wristband and the hub each upload their readings to Firebase over Wi-Fi. The cloud estimates the sleep stage and the Sleep Quality Score, and the web dashboard shows the results.

## Folders
- /wristband : ESP32 code [add file names]
- /hub : Arduino UNO R4 WiFi code [add file names]
- /dashboard : web dashboard code [add file names]

## Wiring
<img width="1920" height="2560" alt="image" src="https://github.com/user-attachments/assets/eefe3598-9141-4305-addf-e9c654931baf" />


## Libraries needed
[Add the libraries you installed, for example for the MAX30102, MPU6050, BME280, BH1750, OLED and Firebase.]

## How to run
1. Install the Arduino IDE and the libraries above.
2. Copy secrets_example.h to secrets.h and enter your own Wi-Fi and Firebase details.
3. Upload the code to each board.
4. Press the start button on the hub to begin recording.

## Status
Done: [add]
In progress: [add]
To do: [add]

## Team
Aqeef Mustaneer, Muhammad Irfan, Muhammad Al Imran, Muhammad Mu'iz Ikhwan
