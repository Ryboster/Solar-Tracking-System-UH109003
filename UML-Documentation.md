# UML Diagrams For The Solar Tracking System (Industrial Software Design Coursework1)

---

## 1. Use Case Diagram

```mermaid
flowchart TD
    subgraph Actors
        A["User"]
        B["Maintenance"]
        C["Sun"]
    end

    subgraph "Solar Tracker System"
        D["Track brightest point in sky"]

        E["Display status & voltage"]
        F["Calibrate / reset position"]
        G["Serial Logger (Arduino IDE Serial Monitor Baud Rate 9600)"]
    end

    D --> E
    A --> E
    A --> G
    B --> F
    B --> G
    C --> D
```

---

## 2. Component Diagram (Hardware + Software Blocks)

```mermaid
flowchart TD
    subgraph A["Arduino Nano (Controller)"]
        B["Firmware (C++ / Arduino)"]
        
        D["Peak-Hold Algorithm"]
        E["PWM Servo Driver (Servo.h)"]
        F["I2C LCD Driver (LiquidCrystal_I2C.h)"]
    end

    subgraph H["Power Supply"]
        I["Phone Charger 5VDC 2A"]
    end
    
    subgraph m["Logging"]
    		mm["Arduino IDE Serial Monitor (9600 Baud Rate)"]
    end

    subgraph J["Sensors"]
        K["HG12322A Solar Cell (0-2.5V)"]
        L["Voltage Divider (X(1/2) on A7)"]
    end

    subgraph M["Actuators"]
        N["SG90 Pan Servo (D7 PWM)"]
        O["SG90 Tilt Servo (D8 PWM)"]
    end

    subgraph P["Display"]
        Q["1602 16x2 I2C LCD"]
    end
    I --> A
    A --> J
    K --> L
    L --> A
    A --> M
    A --> P
    B --> D
    B --> E
    B --> F
    A --> mm
    mm --> A
    
```

---

## 3. Sequence Diagram (Runtime Operation)

```mermaid
sequenceDiagram
    participant A as Arduino Nano
    participant B as HG12322A + Divider (A7)
    participant C as SG90 Pan (D7) x2
    participant D as SG90 Tilt (D8)
    participant E as 1602 I2C LCD
    participant F as Serial Logger

    A->>A: Initialise servos to start angles=0 <br>(safe starting position)
    
    loop For each panAngle (0 to 180, increment=10)
        A->>C: Servo.write(panAngle)
        Note over A,C: each write is delayed by SERVO_DELAY
        
        loop for each tiltAngle (0 to 180, increment=10)
            A->>D: Servo.write(tiltAngle)
            Note over A,D: each write is delayed by SERVO_DELAY ()
            A->>B: analogRead(A7) x 10
            Note over A,B: each read delayed by READ_DELAY ()
            A->>A: voltage = avg * 2.0 (reverse divider)
            alt if voltage > bestVoltage
                A->>A: bestVoltage = voltage<br>bestPan = panAngle<br>bestTilt = tiltAngle
    		end 
            note over A,A: Alternative method would be storing all readings in an array,<br> and determining the best one at the end of scan. Both accomplish <br> the same goal, but the size of the array exceeds Controller EEROM.
            A->>E: I2C.write("Position X:xxx, Y:xxx,<br> STARTUP  V=xx.xx")
            A->>F: serial.write("Position X:xxx, Y:xxx,<br> STARTUP  V=xx.xx")
        end
    end
    
    A->>C: Servo.write(bestPan)
    A->>D: Servo.write(bestTilt)
    A->>E: I2C "Best: V=xx.xx Pan=xxx Tilt=xxx <br> STARTUP"
    A->>F: serial.write("Peak found - holding"
    A->>F: serial.write("STARTUP CONCLUDED")
    

	  loop while power > consumption
    	loop for each pan angle (from (currentPos - increment)<br> to (currentPos + increment) )
      	A->>C: servo.write(pan angle)
        Note over A,C: each write is delayed by SERVO_DELAY ()
      	loop for each tilt angle from (currentPos - increment)<br> to (currentPos + increment) )
        A->>D: servo.write(tilt angle)
        Note over A,D: each write is delayed by SERVO_DELAY ()
        A->>B: analogRead(A7) x 10
      	note over A,B: each read delayed by READ_DELAY
      	A->>A: add pan, tilt, and <br>power readings to array 
        end
      end
      
      A->>C: servo.write(last pan angle)
      A->>D: servo.write(last tilt angle)
      A->>A: Settle delay
      
      
      loop for each reading (x )
      	alt if reading.power > power
         A->>A: highestReading = reading
        end
      end
      
      A->>C: servo.write(highestReading.panAngle)
      A->>D: servo.write(highest.Reading.tiltAngle)
      A->>E: I2C write "Position X:x, Y:x,<br> Power V=xx.xx"
      A->>F: Serial write "Position X:x, Y:x,<br> Power V=xx.xx"
      
      A->>A: sleep(900)
      note over A,A: Alternative measure here <br>could be monitoring diminishing voltage
    end
```

---

## 4. Activity Diagram (Main Control Algorithm – GH.4)

```mermaid
flowchart TD
    A([Power On]) --> B["Initialise servos to start angles"]
    B --> C["For pan: from 0 to 180, increment = 10"]
    C --> D["Move pan servo (D7) to pan<br>wait SERVO_DELAY"]
    D --> E["For tilt: from 0 to 180, increment = 10"]
    E --> F["Move tilt servo (D8) to tilt<br>wait SERVO_DELAY"]
    F --> G["Read filtered solar voltage<br>(10-sample average on A7)"]
    G --> H{voltage > bestVoltage?}
    H -->|True| I["Store bestVoltage + current pan/tilt"]
    H -->|False| J[Continue]
    I --> J
    J --> E
    E -->|tilt done| K[Next pan angle]
    K --> C
    C -->|pan done| L["Move both servos to best angles"]
    L --> M[Log peak values to Serial]
    M --> N[Update LCD with final status]
    N --> O([Steady-state hold position])
```
---

## 5. State Machine Diagram (Controller States)

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Scanning : start_scan() / reset_best()
    Scanning --> Holding : max_voltage_found()
    Scanning --> Error : sensor_timeout OR servo_stall
    Holding --> Scanning : voltage_drop > threshold OR daily_rescan_timer
    Error --> Idle : reset()
    Holding --> Idle : manual_reset()
    Idle --> Error : hardware_fault
```

---

## 6. Deployment Diagram (Physical View)

```mermaid
flowchart TD
    subgraph A["Solar Tracker Assembly"]
        B["Arduino Nano (ATmega168)"]
        C["SG90 Pan Servo (D7)"]
        D["SG90 Tilt Servo (D8)"]
        E["HG12322A Solar Cell"]
        F["Voltage Divider (A7)"]
        G["1602 I2C LCD (PCF8574)"]
        H["3D-printed Stand + Cable Management"]
    end

    subgraph I["Power"]
        J["5V Phone Charger (2A)"]
    end

    subgraph K["Development / Logging Host"]
        L["Laptop (Arduino IDE + Serial Monitor)"]
    end

    J --> B
    B --> C
    B --> D
    B --> F
    F --> E
    B --> G
    B --> L
```
