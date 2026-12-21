# Vital wROOM (VWROOM)

**Sistemas Basados en Computador (SBC) · Grado en Ingeniería de Computadores**<br>
ETSI Sistemas Informáticos · Universidad Politécnica de Madrid

## 1. Grupo: SBC26M01

**Espacio de trabajo:** [SharePoint SBC26M01](https://upm365.sharepoint.com/:u:/r/sites/SBC26M01/SitePages/CollabHome.aspx?d=wa14cfaff6c1b4b5f8ed99308443f8cbf&csf=1&web=2&share=IQD_-kyhG2xfS47ZkwhEP4y_AVZP3yxlBUkYFOGgVTnUvpc&e=jJxnJe)

| Miembro | Nombre y apellidos | Líder |
| :--- | :--- | :---: |
| 1 | Sergio Contreras Álvarez | X |
| 2 | Yasser M'harek M'harek | |
| 3 | Diego Pirajno Muñoz | |
| 4 | Jorge Sánchez Campelo | |

## 2. Objetivo del proyecto

El objetivo principal de este proyecto es diseñar y construir un **sistema distribuido de monitorización y asistencia** orientado al cuidado de personas mayores, compuesto por **6 nodos** (`3 × ESP32-WROOM` y `3 × ESP32-C3 SuperMini`). En condiciones normales **todos los nodos funcionan de forma independiente**, y solo adoptan una **arquitectura maestro-esclavo** en situaciones concretas para garantizar que el sistema siga siendo **tolerante a fallos** y resistente ante dos de los problemas más habituales en entornos reales: **caídas del suministro eléctrico** y **pérdidas de conexión Wi-Fi**.

### ¿Por qué este proyecto?

En el ámbito sociosanitario y del cuidado de mayores, el personal suele enfrentarse a una **alta carga operativa** con tiempo y recursos limitados. Cuando gran parte de la jornada se consume en comprobaciones rutinarias, tareas repetitivas o incidencias derivadas de sistemas poco fiables, resulta mucho más difícil prestar atención personalizada a las situaciones que realmente requieren intervención humana.

Al mismo tiempo, muchas soluciones conectadas fallan justo cuando más se necesitan: si se corta la luz o se pierde la red Wi-Fi, dejan de responder. Por eso decidimos abordar el problema desde una perspectiva de **ingeniería robusta**, donde la tecnología actúe como un **apoyo silencioso y fiable** que no sustituya al cuidado humano, sino que lo refuerce y libere margen de actuación para los cuidadores.

### ¿Dónde se puede utilizar y cómo funciona?

Aunque nuestro prototipo parte de una escala controlada de seis nodos, la arquitectura está pensada para **desplegarse en distintos entornos asistenciales y de vivienda**, adaptando el número de nodos según las dimensiones y necesidades de cada espacio:

* **Residencias de mayores:** distribuyendo los nodos por habitaciones, pasillos o zonas comunes para dar cobertura a todo el centro y centralizando la supervisión en los puntos de control del personal.
* **Viviendas tuteladas y apartamentos sénior:** ofreciendo un seguimiento discreto en las distintas estancias del domicilio sin resultar intrusivo para la rutina diaria del residente.
* **Centros de día:** apoyando al equipo en la atención simultánea de múltiples salas durante los tramos de mayor actividad.
* **Atención domiciliaria:** permitiendo extender este tipo de asistencia al hogar para personas mayores que viven solas o acompañadas por cuidadores no profesionales.


### Impacto social y destinatarios

Nuestro objetivo era ayudar a estos tres grupos de personas:

| Grupo | Situación o reto habitual | Qué aporta nuestro sistema |
| :--- | :--- | :--- |
| **Residentes** | Necesidad de sentirse seguros y atendidos sin perder autonomía ni comodidad en su entorno diario. | Mejora directa de su **calidad de vida y bienestar**, con un entorno mejor supervisado y una atención más ágil. |
| **Trabajadores** | Sobresaturación de trabajo rutinario y dificultad para priorizar lo urgente durante la jornada. | **Apoyo en el día a día y menor carga operativa**, permitiéndoles dedicar su tiempo a los problemas que realmente importan. |
| **Familias** | Incertidumbre y preocupación constante sobre cómo se encuentran y cómo son atendidos sus mayores. | **Tranquilidad y confianza**, sabiendo que están en buenas manos gracias a la combinación de **tecnología fiable y cuidadores humanos**. |

### Enfoque académico y de ingeniería

Desde el punto de vista de la asignatura, nuestro objetivo ha sido **seguir con rigor la teoría vista durante las primeras semanas** y trasladarla de forma fiel a un proyecto real. **La teoría ha sido la base sobre la que hemos cimentado nuestro proyecto**, guiándonos a la hora de **estructurar, diseñar y validar** cada parte del sistema y cuidando el encaje entre lo estudiado en clase y las exigencias de un caso de uso cotidiano.

En el plano técnico, tampoco quisimos quedarnos únicamente en el desarrollo del código ni en una comprobación aislada sobre una *protoboard*. Nos propusimos dar el salto completo y construir un **primer prototipo físico y funcional**, integrando los distintos nodos para demostrar que la solución es **viable y operativa en un entorno real**.

## 3. Prototipo final

![Prototipo final](docs/img/prototipo-final.png)

## 4. Lista de componentes (Bill of Materials, BOM)

| Componente / modelo | Fabricante | Ref. fabricante | Cantidad | Función | Nodo(s) | Proveedor |
| :--- | :--- | :--- | ---: | :--- | :--- | :--- |
| ESP32-WROOM-32 (placa de desarrollo) | Seeit | ESP32-DEV-30P | 3 | Procesamiento y comunicaciones | Central, Inundación, Voz | [RS 286-3990](https://es.rs-online.com/web/p/kits-de-desarrollo-de-microcontroladores/2863990) |
| ESP32-C3 SuperMini | Espressif Systems | ESP32-C3FH4 | 3 | Procesamiento y comunicaciones | Caídas, Puerta, Pastillero | [Electrohobby](https://www.electrohobby.es/esp32/936-esp32-c3-super-mini.html?srsltid=AY6E961Zps8m1oEWqJyL32iF3HLhYUNTwltfHhzSF8AyQsv1qXSd1Ol6) |
| Pmod HYGRO (HDC1080) | Digilent | 410-347 | 1 | Temperatura y humedad (I<sup>2</sup>C) | Central | [RS 136-8072](https://es.rs-online.com/web/p/kits-de-desarrollo-de-sensores/1368072) |
| iAQ-Core P | ams OSRAM | IAQ-CORE P | 1 | Calidad del aire (CO<sub>2</sub> / TVOC) | Central | [RS 102-4163](https://es.rs-online.com/web/p/circuitos-integrados-de-sensores-ambientales/1024163) |
| LDR (fotorresistencia) | Luna Optoelectronics | NSL-19M51 | 1 | Medición de luminosidad | Central | [RS 914-6710](https://es.rs-online.com/web/p/circuitos-integrados-de-sensores-de-luz-y-de-color/9146710) |
| MPU6050 | TDK InvenSense | GY-521 | 1 | Detección de caídas (acelerómetro / giroscopio) | Caídas | [BricoGeek](https://tienda.bricogeek.com/acelerometros/1682-modulo-gy-521-acelerometro-y-giroscopio-mpu-6050.html) |
| Sensor de agua Grove | Seeed Studio | 101020018 | 1 | Detección de inundación / presencia de agua | Inundación | [RS 174-3242](https://es.rs-online.com/web/p/kits-de-desarrollo-de-sensores/1743242) |
| Sensor magnético | Hamlin | MDRR-DT-15-20-F | 1 | Detección de apertura y cierre de puerta | Puerta | [RS 905-8893](https://es.rs-online.com/web/p/interruptores-reed/9058893) |
| Pmod MIC3 | Digilent | 410-312 | 1 | Captación de ruido / voz ambiental (SPI) | Voz | [RS 134-6475](https://es.rs-online.com/web/p/kits-de-desarrollo-de-sensores/1346475) |
| Pantalla OLED | Digilent | 410-323 | 2 | Visualización de estado y avisos | Central, Pastillero | [RS 134-6481](https://es.rs-online.com/web/p/kits-de-desarrollo-de-sensores/1346481) |
| Servomotor | DFRobot | SER0006 | 1 | Accionamiento mecánico del pastillero | Pastillero | [RS 204-9891](https://es.rs-online.com/web/p/kits-de-robots-educativos/2049891) |
| Botón (pulsador) | Genérico | Pulsador táctil 6×6 mm | 1 | Interacción del usuario | Pastillero | [Amazon](https://www.amazon.es/DAOKAI-interruptor-moment%C3%A1neo-componentes-electr%C3%B3nicos/dp/B09WVFHMSV/ref=sxin_14_pa_sp_search_thematic_sspa?__mk_es_ES=%C3%85M%C3%85%C5%BD%C3%95%C3%91&content-id=amzn1.sym.bb50d915-8d7e-43f9-a347-be880ac76046%3Aamzn1.sym.bb50d915-8d7e-43f9-a347-be880ac76046&crid=1ZGUQZQKUY7U4&cv_ct_cx=pulsador%2B6x6&keywords=pulsador%2B6x6&pd_rd_i=B09WVFHMSV&pd_rd_r=0ddb2922-3b66-4b48-aaa4-ceb679fb5ce5&pd_rd_w=9FE4w&pd_rd_wg=ai95y&pf_rd_p=bb50d915-8d7e-43f9-a347-be880ac76046&pf_rd_r=FW1W3Q1RQK99M2JT00GC&qid=1797713976&sbo=RZvfv%2F%2FHxDF%2BO5021pAnSA%3D%3D&sprefix=pulsador%2B6x6%2Caps%2C95&sr=1-3-dddeab33-7095-47b2-8f68-ab1390142356-spons&aref=VgVYaj1Q34&sp_csd=d2lkZ2V0TmFtZT1zcF9zZWFyY2hfdGhlbWF0aWM&th=1) |
| LED | Genérico | LED estándar 5 mm | 1 | Señalización visual y alertas | Pastillero | [Electrohobby](https://www.electrohobby.es/diodo-led/227-led-rojo.html) |
| Protoboard pequeña (170 puntos) | electrocomponentes | NEGRO 170p | 1 | Montaje y conexiones | Central | [electrocomponentes](https://www.electrocomponentes.es/placas/274-mini-protoboard-170-puntos-enlazable-negro.html) |
| Resistencia 10 kΩ | Electrohobby | RESISTENCIA10K | 1 |Circuito LDR / Circuito medidor de bateria | Central | [Electrohobby](https://www.electrohobby.es/resistencia-fija/610-resistencia-10k.html) |
| Resistencia 100 kΩ | Electrohobby | RKIT600 | 12 | Circuito medidor de bateria | Todos (6) | [Electrohobby](https://www.electrohobby.es/resistencia-fija/376-kit-resistencias.html) |
| Condensador 100 nF | Electrohobby | 104CMULTI | 6 | Desacoplo / filtrado (1 por nodo) | Todos (6) | [Electrohobby](https://www.electrohobby.es/condensadores/983-condensador-multicapa-100-nf.html) |
| Cables Dupont macho-hembra | Electrohobby | CD10MH |~ 50 | Interconexión | Todos (6) | [Electrohobby](https://www.electrohobby.es/cables-dupont/624-cable-dupont-10cm-m-h.html) |
| Portapilas (pack de 4 pilas) | 	‎KUOQIY | K003QY01 | 5 | Soporte de alimentación | Central, Caídas, Inundación, Puerta, Voz | [Amazon](https://www.amazon.es/Interruptor-Encendido-Almacenamiento-Pl%C3%A1stico-Tornillo/dp/B09XQZ8ZQ2/ref=mp_s_a_1_17?crid=3OU6TVUG41JLP&dib=eyJ2IjoiMSJ9.efas4MtJSIHe2XfvzYzIgQHjFHiwrOsERYvJvTgciP7SEaB1mVmEZ91zi0aXnCxR87uZrw4ovaq-9s1pNugYncHsM3qUz47yJDwZQrwerFK6DGc3xB7EcSQ3uQ7IGFo-Iri8__lKnd2GlfOmp-ZT8OaOnHMSfOeTbOaigG-oz8Y.04tl82yG4MNx8S_pcAI_DohZbYVnSL8ye0CmDVk8oq0&dib_tag=se&keywords=portapilas%2Baa%2B4%2Bpilas&qid=1796847839&sprefix=portapilas%2Baa%2Caps%2C121&sr=8-17&th=1) |
| Pila recargable 1,2 V NiMH | Ansmann | 5035442 | 20 | Alimentación autónoma (4 por nodo) | Central, Caídas, Inundación, Puerta, Voz | [RS 703-3515](https://es.rs-online.com/web/p/pilas-recargables-aa/7033515) |
| Batería pequeña 3 V | RS PRO | CR2032 | 1 | Alimentación autónoma | Pastillero | [RS 866-0672](https://es.rs-online.com/web/p/pilas-de-boton/8660672) |
| Cable USB | Electrohobby | CUSBC | 3 | Programación y/o alimentación | Central, Inundación, Voz | [Electrohobby](https://www.electrohobby.es/cables-usb/590-cable-usb-tipo-c.html) |
| Filamento PLA 1.75 mm | Smart Materials 3D | B0FG2NLM8S | ~ 1/1.5 kg| Impresión 3D de carcasas | Todos (6) | [Amazon](https://www.amazon.es/SMARTFIL-Filamento-impresi%C3%B3n-polil%C3%A1ctico-facilidad/dp/B0FG2NLM8S?th=1) |
| Tornillos | Genérico | DIN 7505-A | ~ 30| Sujección | Todos (6) | [Ugatu](https://www.ugatu.com/tornillos/para-madera/din-7505-a.html) |

<details>
<summary><strong>Ver desglose de componentes por nodo</strong></summary>

* **Nodo central:** `ESP32-WROOM-32`, `Pmod HYGRO`, `iAQ-Core C`, `LDR`, pantalla `OLED`, protoboard pequeña (170 puntos) , `1 ×` resistencia 10 kΩ, `2 ×` resistencia 100 kΩ, `1 ×` condensador 100 nF, cables Dupont M-H, portapilas (4 pilas), `4 ×` pilas 1,2 V NiMH, cable USB, tornillos y carcasa en filamento PLA.
* **Nodo caídas:** `ESP32-C3 SuperMini`, `MPU6050`, `2 ×` resistencia 100 kΩ, `1 ×` condensador 100 nF, cables Dupont M-H, portapilas (4 pilas), `4 ×` pilas 1,2 V NiMH, tornillos y carcasa en filamento PLA.
* **Nodo inundación:** `ESP32-WROOM-32`, sensor de agua Grove, `2 ×` resistencia 100 kΩ, `1 ×` condensador 100 nF, cables Dupont M-H, portapilas (4 pilas), `4 ×` pilas 1,2 V NiMH, cable USB, tornillos y carcasa en filamento PLA.
* **Nodo puerta:** `ESP32-C3 SuperMini`, sensor magnético, `2 ×` resistencia 100 kΩ, `1 ×` condensador 100 nF, cables Dupont M-H, portapilas (4 pilas), `4 ×` pilas 1,2 V NiMH, tornillos y carcasa en filamento PLA.
* **Nodo voz:** `ESP32-WROOM-32`, `Pmod MIC3`, `2 ×` resistencia 100 kΩ, `1 ×` condensador 100 nF, cables Dupont M-H, portapilas (4 pilas), `4 ×` pilas 1,2 V NiMH, cable USB, tornillos y carcasa en filamento PLA.
* **Nodo pastillero:** `ESP32-C3 SuperMini`, servomotor, pantalla `OLED`, botón, `LED`, `2 ×` resistencia 100 kΩ, `1 ×` condensador 100 nF, cables Dupont M-H, batería pequeña 5 V, tornillos y carcasa en filamento PLA.

</details>

## 5. Arquitectura del sistema (SysML)

### 5.1. Diagrama de definición de bloques (BDD)

![BDD integrado de Vital WROOM](docs/img/VitalWROOM-Diagramas/docs/img/5.1-bdd-integrado.svg)

*Figura 5.1. Composición de Vital WROOM en seis nodos, con sus placas, periféricos y módulos de firmware.*

### 5.2. Diagrama de bloques internos (IBD)

![IBD general de Vital WROOM](docs/img/VitalWROOM-Diagramas/docs/img/5.2-ibd-sistema.svg)

*Figura 5.2. Conexiones Wi‑Fi de los seis nodos, comunicación MQTT con ThingsBoard y acceso de Puerta y Pastillero al buzón HTTP de Central.*

#### IBD de cada nodo

![IBD de Central](docs/img/VitalWROOM-Diagramas/docs/img/5.2-ibd-central.svg)

*Figura 5.3. Bus I²C compartido por la OLED, el Pmod HYGRO y el iAQ-Core, y entradas analógicas de luz y alimentación.*

![IBD de Puerta](docs/img/VitalWROOM-Diagramas/docs/img/5.2-ibd-puerta.svg)

*Figura 5.4. Conexión del contacto magnético a GPIO4 y medición de batería por ADC.*

![IBD de Inundación](docs/img/VitalWROOM-Diagramas/docs/img/5.2-ibd-inundacion.svg)

*Figura 5.5. Conexión del sensor de agua Grove a GPIO27 y medición de batería en GPIO36.*

![IBD de Pastillero](docs/img/VitalWROOM-Diagramas/docs/img/5.2-ibd-pastillero.svg)

*Figura 5.6. Conexiones del servo, la OLED, el LED de estado, el pulsador y la medición de batería.*

![IBD de Voz](docs/img/VitalWROOM-Diagramas/docs/img/5.2-ibd-voz.svg)

*Figura 5.7. Conexión digital del micrófono Pmod MIC3 a la ESP32-WROOM-32.*

![IBD de Caídas](docs/img/VitalWROOM-Diagramas/docs/img/5.2-ibd-caidas.svg)

*Figura 5.8. Bus I²C e interrupción del MPU6050, con medición de batería opcional.*

### 5.3. Arquitectura lógica del firmware

![Arquitectura lógica del firmware](docs/img/VitalWROOM-Diagramas/docs/img/5.3-firmware-general.svg)

*Figura 5.9. Arranque independiente de cada firmware y dependencias de sus módulos de adquisición, procesamiento y comunicación.*

Central mide la temperatura, la humedad y la calidad del aire cada 10 segundos, y la luz y la alimentación cada 2 segundos. Publica el último estado por MQTT en ThingsBoard con un periodo nominal de 15 segundos. Si pierde la conexión con el bróker, conserva hasta 100 registros en RAM y los reenvía al reconectar. Central sincroniza su reloj por SNTP e incluye marcas temporales Unix en milisegundos cuando dispone de una hora válida.

Inundación conserva los cambios pendientes en memoria RTC y programa un despertar a los 30 segundos si queda un cambio por enviar o si la inundación continúa. Caídas toma muestras del MPU6050 a 100 Hz y guarda hasta 16 avisos en NVS hasta recibir la confirmación de publicación MQTT con QoS 1.

[Proyecto editable en Papyrus](docs/img/VitalWROOM-Diagramas/docs/papyrus/VitalWROOM/)

### 5.4. Parámetros técnicos del firmware

**Parámetros comunes a los seis nodos**

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
| ESP-IDF | 5.3.1 | [`sdkconfig.defaults` de Central](Codigos/VWRM-Central/sdkconfig.defaults), [`sdkconfig.defaults` de Pastillero](Codigos/VWRM-Pastillero/sdkconfig.defaults) |
| Memoria flash | 4 MB por nodo | [`sdkconfig.defaults` de Central](Codigos/VWRM-Central/sdkconfig.defaults), [`sdkconfig.defaults` de Caídas](Codigos/VWRM-Caidas/sdkconfig.defaults) |

#### 5.4.1. Nodo Central (ESP32-WROOM-32)

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
| Firmware | `V1.0.1` | [`main/ota/ota.h`](Codigos/VWRM-Central/main/ota/ota.h) |
| Puerto MQTT | `1883` (TCP) | [`sdkconfig.defaults`](Codigos/VWRM-Central/sdkconfig.defaults) |
| Muestreo | 10 s para temperatura, humedad y calidad del aire. 2 s para luz y alimentación. | [`main/application/node_manager.c`](Codigos/VWRM-Central/main/application/node_manager.c) |
| Envío periódico de telemetría | 15 s | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Central/main/thingsboard/thingsboard.c) |
| Particiones OTA | `ota_0` y `ota_1`, 1536 KiB cada una | [`partitions.csv`](Codigos/VWRM-Central/partitions.csv) |
| Pmod HYGRO | I²C `0x40`, SDA `GPIO21` y SCL `GPIO22` | [`main/initialization/initialization.h`](Codigos/VWRM-Central/main/initialization/initialization.h) |
| iAQ-Core | I²C `0x5A`, SDA `GPIO21` y SCL `GPIO22` | [`main/initialization/initialization.h`](Codigos/VWRM-Central/main/initialization/initialization.h) |
| LDR | Entrada analógica `GPIO34` | [`main/sensors/light_sensor.c`](Codigos/VWRM-Central/main/sensors/light_sensor.c) |
| Pantalla OLED SSD1306 | I²C `0x3C`, SDA `GPIO21` y SCL `GPIO22` | [`main/initialization/initialization.h`](Codigos/VWRM-Central/main/initialization/initialization.h) |
| Monitor de alimentación | `GPIO32` para la medida de batería y `GPIO35` para detectar alimentación externa | [`main/initialization/initialization.h`](Codigos/VWRM-Central/main/initialization/initialization.h) |

#### 5.4.2. Nodo Caídas (ESP32-C3 SuperMini)

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
| Firmware | `V4` | [`CMakeLists.txt`](Codigos/VWRM-Caidas/CMakeLists.txt) |
| Puerto MQTT | `8883` (TLS) | [`main/Kconfig.projbuild`](Codigos/VWRM-Caidas/main/Kconfig.projbuild) |
| Frecuencia de muestreo del MPU6050 | 100 Hz (una muestra cada 10 ms) | [`main/mpu6050/mpu6050.h`](Codigos/VWRM-Caidas/main/mpu6050/mpu6050.h) |
| Particiones OTA | `ota_0` y `ota_1`, 1792 KiB cada una | [`partitions.csv`](Codigos/VWRM-Caidas/partitions.csv) |
| MPU6050 | I²C `0x68` o `0x69` (detección automática), SDA `GPIO4`, SCL `GPIO5` e INT `GPIO3` por defecto | [`main/mpu6050/mpu6050.c`](Codigos/VWRM-Caidas/main/mpu6050/mpu6050.c), [`main/Kconfig.projbuild`](Codigos/VWRM-Caidas/main/Kconfig.projbuild) |
| Medida de batería | Entrada analógica `GPIO0` si se habilita. Desactivada por defecto. | [`main/Kconfig.projbuild`](Codigos/VWRM-Caidas/main/Kconfig.projbuild) |

#### 5.4.3. Nodo Inundación (ESP32-WROOM-32)

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
| Firmware | `V3` | [`main/ota/ota.h`](Codigos/VWRM-Inundacion/main/ota/ota.h) |
| Puerto MQTT | `1883` (TCP) | [`main/Kconfig.projbuild`](Codigos/VWRM-Inundacion/main/Kconfig.projbuild) |
| Intervalo de despertar | 30 s cuando hay un envío pendiente o sigue el seguimiento de agua. Despertar periódico para consultar el buzón del Central. | [`main/flood_detection/flood_detector.c`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.c) |
| Particiones OTA | `ota_0` y `ota_1`, 1856 KiB cada una | [`partitions.csv`](Codigos/VWRM-Inundacion/partitions.csv) |
| Sensor de agua Grove | Entrada digital `GPIO27`, nivel bajo al detectar agua | [`flood_detector.h`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.h), [`flood_detector.c`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.c) |
| Medida de batería | Entrada analógica `GPIO36` | [`main/flood_detection/flood_detector.c`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.c) |

#### 5.4.4. Nodo Puerta (ESP32-C3 SuperMini)

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
| Firmware | `V1.0.7` | [`main/ota/ota.h`](Codigos/VWRM-Puerta/main/ota/ota.h) |
| Puerto MQTT | `1883` (TCP) | [`main/Kconfig.projbuild`](Codigos/VWRM-Puerta/main/Kconfig.projbuild) |
| Despertar por temporizador | 60 min para revisar credenciales. También despierta al abrirse la puerta. | [`main/door/door.c`](Codigos/VWRM-Puerta/main/door/door.c) |
| Particiones OTA | `ota_0` y `ota_1`, 1856 KiB cada una | [`partitions.csv`](Codigos/VWRM-Puerta/partitions.csv) |
| Contacto magnético | Entrada digital `GPIO4`, nivel alto con la puerta abierta | [`main/door/door.c`](Codigos/VWRM-Puerta/main/door/door.c), [`main/door/door.h`](Codigos/VWRM-Puerta/main/door/door.h) |
| Medida de batería | Entrada analógica `GPIO0` | [`main/door/door.c`](Codigos/VWRM-Puerta/main/door/door.c) |

#### 5.4.5. Nodo Voz (ESP32-WROOM-32)

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
| Firmware | `V1.0.1` | [`main/ota/ota.h`](Codigos/VWRM-Voz/main/ota/ota.h) |
| Puerto MQTT | `1883` (TCP) | [`main/Kconfig.projbuild`](Codigos/VWRM-Voz/main/Kconfig.projbuild) |
| Frecuencia de muestreo de audio | 8 kHz | [`main/voice/voice.c`](Codigos/VWRM-Voz/main/voice/voice.c) |
| Particiones OTA | `ota_0` y `ota_1`, 1792 KiB cada una | [`partitions.csv`](Codigos/VWRM-Voz/partitions.csv) |
| Micrófono Pmod MIC3 | CS `GPIO27`, reloj `GPIO18` y datos `GPIO19` | [`main/voice/voice.c`](Codigos/VWRM-Voz/main/voice/voice.c) |

#### 5.4.6. Nodo Pastillero (ESP32-C3 SuperMini)

| Parámetro | Valor configurado | Referencia |
| --- | --- | --- |
| Firmware | `V2.0.2` | [`main/ota/ota.h`](Codigos/VWRM-Pastillero/main/ota/ota.h) |
| Puerto MQTT | `1883` (TCP) | [`main/Kconfig.projbuild`](Codigos/VWRM-Pastillero/main/Kconfig.projbuild) |
| Plazo para confirmar la toma | 15 min | [`sdkconfig.defaults`](Codigos/VWRM-Pastillero/sdkconfig.defaults) |
| Particiones OTA | `ota_0` y `ota_1`, 1856 KiB cada una | [`partitions.csv`](Codigos/VWRM-Pastillero/partitions.csv) |
| Servomotor | PWM en `GPIO4` a 50 Hz, pulsos de 610 a 2440 µs | [`sdkconfig.defaults`](Codigos/VWRM-Pastillero/sdkconfig.defaults), [`main/servo/servo.c`](Codigos/VWRM-Pastillero/main/servo/servo.c) |
| Pantalla OLED SSD1306 | I²C `0x3C`, SDA `GPIO5` y SCL `GPIO6` | [`sdkconfig.defaults`](Codigos/VWRM-Pastillero/sdkconfig.defaults), [`components/ssd1306/ssd1306.h`](Codigos/VWRM-Pastillero/components/ssd1306/ssd1306.h) |
| LED de estado | Salida digital `GPIO7` | [`sdkconfig.defaults`](Codigos/VWRM-Pastillero/sdkconfig.defaults) |
| Pulsador de confirmación | Entrada digital `GPIO9`, activa a nivel bajo | [`sdkconfig.defaults`](Codigos/VWRM-Pastillero/sdkconfig.defaults), [`main/button/button.c`](Codigos/VWRM-Pastillero/main/button/button.c) |
| Medida de batería | Entrada analógica `GPIO0` | [`sdkconfig.defaults`](Codigos/VWRM-Pastillero/sdkconfig.defaults) |
## 6. Diseño electrónico y conexiones

### 6.1. Circuito esquemático

#### 6.1.1. Nodo central (ESP32-WROOM-32)
![Circuito esquemático nodo central](docs/img/vwrm-nodo-central.png)
**Herramienta:** Cirkit Designer IDE

#### 6.1.2. Nodo caídas (ESP32-C3 SuperMini)
![Circuito esquemático nodo caídas](docs/img/vwrm-nodo-caidas.png)
**Herramienta:** Cirkit Designer IDE

#### 6.1.3. Nodo inundación (ESP32-WROOM-32)
![Circuito esquemático nodo inundación](docs/img/vwrm-nodo-inundacion.png)
**Herramienta:** Cirkit Designer IDE

#### 6.1.4. Nodo puerta (ESP32-C3 SuperMini)
![Circuito esquemático nodo puerta](docs/img/vwrm-nodo-puerta.png)
**Herramienta:** Cirkit Designer IDE

#### 6.1.5. Nodo voz (ESP32-WROOM-32)
![Circuito esquemático nodo voz](docs/img/vwrm-nodo-voz.png)
**Herramienta:** Cirkit Designer IDE

#### 6.1.6. Nodo pastillero (ESP32-C3 SuperMini)
![Circuito esquemático nodo pastillero](docs/img/vwrm-nodo-pastillero.png)
**Herramienta:** Cirkit Designer IDE

### 6.2. Pinout de conexiones

#### 6.2.1. Nodo central (ESP32-WROOM-32)

| Pin ESP32 | Componente(s) | Pin periférico | Señal / función |
| :--- | :--- | :--- | :--- |
| GPIO21 | OLED SSD1306 (`0x3C`), Pmod HYGRO HDC1080 (`0x40`), iAQ-Core (`0x5A`) | SDA | I<sup>2</sup>C: datos (bus compartido) |
| GPIO22 | OLED SSD1306 (`0x3C`), Pmod HYGRO HDC1080 (`0x40`), iAQ-Core (`0x5A`) | SCL | I<sup>2</sup>C: reloj (bus compartido) |
| GPIO34 | LDR + resistencia 10 kΩ | Punto medio del divisor | Lectura analógica de luminosidad |
| GPIO32 | Divisor de batería (2 × 100 kΩ + condensador 100 nF) | Punto medio | Lectura ADC de batería (3,00–4,05 V) |
| GPIO35 | Señal de presencia de fuente externa (0–3,3 V) | Señal adaptada | Detección de red (> 2 V red, < 1 V batería) |
| 3V3 | OLED SSD1306, Pmod HYGRO, iAQ-Core, LDR | VCC | Alimentación 3,3 V |
| GND | OLED SSD1306, Pmod HYGRO, iAQ-Core, LDR, divisor de batería | GND | Masa común |

#### 6.2.2. Nodo caídas (ESP32-C3 SuperMini)

| Pin ESP32 | Componente(s) | Pin periférico | Señal / función |
| :--- | :--- | :--- | :--- |
| GPIO4 | GY-521 (MPU6050 / ICM-20689) | SDA | I<sup>2</sup>C: datos |
| GPIO5 | GY-521 (MPU6050 / ICM-20689) | SCL | I<sup>2</sup>C: reloj |
| GPIO3 | GY-521 (MPU6050 / ICM-20689) | INT | Interrupción |
| GPIO__ | Divisor de batería (2 × 100 kΩ + condensador 100 nF) | Punto medio | Lectura ADC de batería |
| 3V3 | GY-521 (MPU6050 / ICM-20689) | VCC | Alimentación 3,3 V |
| GND | GY-521 (MPU6050 / ICM-20689), divisor de batería | GND, AD0 | Masa común y dirección I<sup>2</sup>C `0x68` |
| — | GY-521 (MPU6050 / ICM-20689) | XDA, XCL | Sin conectar |

#### 6.2.3. Nodo inundación (ESP32-WROOM-32)

| Pin ESP32 | Componente(s) | Pin periférico | Señal / función |
| :--- | :--- | :--- | :--- |
| GPIO27 | Water Sensor tipo Grove | SIG | Señal digital 0–3,3 V (seco = 1, mojado = 0) |
| GPIO36 (VP/SVP) | Divisor de batería (2 × 100 kΩ + condensador 100 nF) | Punto medio | Lectura ADC de batería (3,30–4,20 V) |
| 3V3 | Water Sensor tipo Grove | VCC | Alimentación 3,3 V |
| GND | Water Sensor tipo Grove, divisor de batería | GND | Masa común |
| — | Water Sensor tipo Grove | NC | Sin conectar |

#### 6.2.4. Nodo puerta (ESP32-C3 SuperMini)

| Pin ESP32 | Componente(s) | Pin periférico | Señal / función |
| :--- | :--- | :--- | :--- |
| GPIO4 | Sensor magnético de contacto seco | Cable 1 | Apertura y cierre (*pull-up* interna; cerrado = 0, abierto = 1) |
| GPIO0 | Divisor de batería (2 × 100 kΩ + condensador 100 nF) | Punto medio | Lectura ADC de batería (3,30–4,20 V) |
| GND | Sensor magnético, divisor de batería | Cable 2 / − | Masa común |

#### 6.2.5. Nodo voz (ESP32-WROOM-32)

| Pin ESP32 | Componente(s) | Pin periférico | Señal / función |
| :--- | :--- | :--- | :--- |
| GPIO27 | Pmod MIC3 (digital) | Pin 1 (CS) | SPI: selección del micrófono |
| GPIO19 | Pmod MIC3 (digital) | Pin 3 (MISO / DATO) | SPI: datos hacia ESP32 |
| GPIO18 | Pmod MIC3 (digital) | Pin 4 (SCK) | SPI: reloj |
| GPIO__ | Divisor de batería (2 × 100 kΩ + condensador 100 nF) | Punto medio | Lectura ADC de batería |
| 3V3 | Pmod MIC3 (digital) | Pin 6 (VCC) | Alimentación 3,3 V |
| GND | Pmod MIC3, divisor de batería | Pin 5 (GND) / − | Masa común |
| — | Pmod MIC3 (digital) | Pin 2 (NC) | Sin conectar |

#### 6.2.6. Nodo pastillero (ESP32-C3 SuperMini)

| Pin ESP32 | Componente(s) | Pin periférico | Señal / función |
| :--- | :--- | :--- | :--- |
| GPIO4 | Servomotor | Señal (naranja) | Control PWM |
| GPIO5 | Pantalla OLED | SDA | I<sup>2</sup>C: datos |
| GPIO6 | Pantalla OLED | SCL | I<sup>2</sup>C: reloj |
| GPIO7 | LED | Ánodo (+ resistencia 100 Ω en serie) | Salida digital / aviso luminoso |
| GPIO9 | Pulsador | Terminal 1 | Entrada digital (*pull-up* interna) |
| GPIO0 | Divisor de batería (2 × 100 kΩ + condensador 100 nF) | Punto medio | Lectura ADC de batería (3,30–4,20 V) |
| 3V3 | Pantalla OLED | VCC | Alimentación 3,3 V |
| Fuente 5 V | Servomotor | Positivo (rojo) | Alimentación 5 V |
| GND | Servomotor, OLED, LED, pulsador, divisor de batería | GND / cátodo / marrón | Masa común |

## 7. Casos de uso y vídeos demostrativos

| ID | Caso de uso | Acción del usuario o evento | Resultado esperado | Vídeo (MM:SS) | Evidencia visual | Enlace |
| :--- | :--- | :--- | :--- | :---: | :--- | :---: |
| CU-01 | **Vídeo general comercial** | Reproducción del recorrido completo del sistema (introducción, arquitectura maestro-esclavo, vídeos de cada módulo y cierre). | Comprensión global del funcionamiento conjunto del sistema, la arquitectura maestro-esclavo y cada caso de uso. | 00:00–04:15 | Sí: introducción con arquitectura maestro-esclavo, explicación completa de cada vídeo independiente y cierre final. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQAzaheZkk_dR6aCbL4iIvv1AQ42Ji6ZlbnI41IPN-2OQ6w?e=ex6VRu) |
| CU-02 | **Vídeo general técnico** | Recorrido técnico de los seis nodos: cómo arranca cada firmware, cómo se comporta el sistema ante una caída de la red Wi‑Fi o de la electricidad y cómo se relacionan los nodos con el Central. | Comprensión de la arquitectura conjunta: nodos independientes en condiciones normales, buzón del Central para entregar credenciales y adopción del rol maestro solo en situaciones de emergencia.|00:00 - 20:58  | Sí: esquema de la arquitectura, comportamiento ante fallo de red o luz, y resumen de cada nodo. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQAysfJ-ibM4QbCIqrdg_zGXAc2zcyx8LI_tFYs2-_2ktH0?e=L1LXkM) |
| CU-03 | Vídeo comercial — Nodo central | Puesta en marcha y consulta de las telemetrías y alertas vinculadas al nodo central. | Visualización correcta de las telemetrías actuales, su vista en Telegram y los avisos relacionados con el nodo. | 00:00–00:24 | Sí: aspecto físico del nodo, ubicación de conexión, telemetrías actuales, vista de telemetrías en Telegram y avisos de Telegram de este nodo. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQC_v3tKJ5P4Q6DPwduyk6MyAcH5Qh4ywgiscf0f4BvcAdw?e=fBEzP9) |
| CU-04 | Vídeo técnico — Nodo central | Explicación del nodo central: sensores, bus I²C, pantalla OLED, SoftAP y buzón de credenciales, publicación en ThingsBoard y gestión de la alimentación. | Se entiende cómo el Central mide temperatura, humedad, calidad del aire, luz y alimentación, cómo publica por MQTT, cómo atiende a los satélites mediante el buzón HTTP y cómo ahorra energía con batería. | 00:00 - 03:08 | Sí: aspecto físico y conexiones del nodo, módulos del firmware, flujo de medidas hacia ThingsBoard y funcionamiento del buzón y del punto de acceso. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQA_uz7ZGncyRKBwJ9uGLXBgAfgQG8Fd_y15IwtsFViDcV8?e=4dZ46G ) |
| CU-05 | Vídeo comercial — Nodo caídas | Consulta del estado del nodo y ocurrencia/simulación de una caída. | ThingsBoard actualiza la telemetría reflejando la caída y Telegram envía el aviso correspondiente. | 00:00–00:35 | Sí: aspecto físico del nodo, ubicación de conexión, telemetría actual y cambio en ThingsBoard al detectar una caída, y aviso en Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQDfjhmgRFHwRJkENG2NQOcHATywn19PtJgl5VNJTBJapQQ?e=zapQWn) |
| CU-06 | Vídeo técnico — Nodo caídas | Explicación del nodo de caídas: lectura del MPU6050 a 100 Hz, algoritmo de detección y envío del aviso. | Se entiende cómo el nodo detecta un impacto seguido de quietud, cómo guarda el aviso hasta recibir la confirmación de ThingsBoard y cómo ahorra energía con sueño ligero e interrupción de movimiento. | 00:00 - 02:21 | Sí: aspecto físico y conexiones del MPU6050, módulos del firmware, esquema del algoritmo (impacto y quietud) y flujo del aviso hacia ThingsBoard y Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQD6QgvBbMEFQK7xeXZY8l56AfDsY8ueTYLLHnmyEo-MX7c?e=eMrv59) |
| CU-07 | Vídeo comercial — Nodo inundación | Consulta del estado del nodo y detección de una inundación. | ThingsBoard actualiza la telemetría reflejando la inundación y Telegram envía el aviso correspondiente. | 00:00–00:29 | Sí: aspecto físico del nodo, telemetría actual y cambio en ThingsBoard al detectar una inundación, y aviso en Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQA1NfOVNcbiQZ4onXBe4XIhAY9vjIZcDGibLJpXPmfRVn0?e=uA6oHc) |
| CU-08 | Vídeo técnico — Nodo inundación | Explicación del nodo de inundación: sensor de agua en GPIO27, sueño profundo, estado pendiente en memoria RTC y alimentación con corriente y pilas de emergencia. | Se entiende cómo el nodo duerme hasta detectar agua, cómo reintenta el envío si no hay conexión y cómo consulta periódicamente el buzón del Central. | 00:00 - 02:17 | Sí: aspecto físico y conexiones del sensor, ciclo de sueño y despertar, y flujo del aviso hacia ThingsBoard y Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQAjTKvap65KR6KKZVNabB9tAUCeHB1tH51Y4OL3gXrBO-Q?e=LeW812) |
| CU-09 | Vídeo comercial — Nodo puerta | Apertura de la puerta monitorizada (incluyendo un horario en el que el residente no debería salir). | ThingsBoard refleja el estado de puerta abierta y, si ocurre fuera del horario permitido, se envía el aviso a Telegram. | 00:00–00:22 | Sí: aspecto físico del nodo, ubicación de colocación, telemetría actual y cambio en ThingsBoard al detectar la puerta abierta, y aviso en Telegram en horario no permitido. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQCOUb-REInxSJ5JP92xix6jAZcYUMONr-ppxqGKFx_-Kf0?e=6113NF) |
| CU-10 | Vídeo técnico — Nodo puerta | Explicación del nodo de puerta: contacto magnético en GPIO4, sueño profundo, franja nocturna y consulta de credenciales en el buzón del Central. | Se entiende cómo el nodo despierta al abrirse la puerta, cómo decide si el aviso es fuera de horario y cómo recibe nuevas credenciales por el buzón o por el punto de acceso de respaldo del Central. | 00:00 - 02:09 | Sí: aspecto físico y conexiones del contacto, ciclo de sueño y despertar, y flujo del aviso hacia ThingsBoard y Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQBujmCppbYqS7I7e8myrtvqAQu-s3-NjplC9Fe_LVMpY_8?e=x0atRe) |
| CU-11 | Vídeo comercial — Nodo voz | Emisión de un comando de voz ante el nodo. | ThingsBoard actualiza la telemetría reflejando la detección del comando y Telegram envía el aviso del comando registrado. | 00:00–00:23 | Sí: aspecto físico del nodo, ubicación de colocación, telemetría actual y cambio en ThingsBoard al detectar el comando de voz, y aviso en Telegram del comando enviado. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQAMz544pzELRrLbndRlDOHAAQG27FUwotvbyK5JmSUuq-w?e=RQhd8r) |
| CU-12 | Vídeo técnico — Nodo voz | Explicación del nodo de voz: captura de audio con el Pmod MIC3, detección de comandos y envío de eventos. | Se entiende cómo el nodo captura y clasifica los comandos de voz en el propio dispositivo, cómo los envía a ThingsBoard y cómo gestiona la energía y la actualización remota. | 00:00 - 02:16 | Sí: aspecto físico y conexiones del micrófono, módulos del firmware, flujo del comando de voz hacia ThingsBoard y Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQAjdNs0Tx7oR4nH8X4NzN0kAb44QsjmO_pvwFXhezahgEs?e=gLRfFu) |
| CU-13 | Vídeo comercial — Nodo pastillero | Envío remoto de la dispensación (comunicación bidireccional), extracción de la pastilla y confirmación de la recogida. | El pastillero dispensa la toma, actualiza la telemetría en ThingsBoard, registra la confirmación de recogida y envía el aviso por Telegram. | 00:00–00:41 | Sí: aspecto físico y colocación del pastillero, proceso de coger una pastilla, comunicación bidireccional de dispensación, telemetría en ThingsBoard, confirmación de recogida y aviso por Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQClMmAtYTWNSIoOSP4a7DZZASd9w_6XTJkMZFH2Vox7aDQ?e=kFYSxJ) |
| CU-14 | Vídeo técnico — Nodo pastillero | Explicación del nodo pastillero: mecanismo con servomotor, pulsador de confirmación, OLED, LED y programación de tomas. | Se entiende cómo el servo gira un compartimento por dispensación, cómo se confirma la recogida con el pulsador, cómo se reciben las órdenes de ThingsBoard y cómo se ahorra energía. | 00:00 - 02:23 | Sí: aspecto físico y mecanismo interior del pastillero, conexiones, módulos del firmware y flujo de la dispensación y su confirmación hacia ThingsBoard. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQBD8fkyFD2GTYW6YuNOQFaeATKpZja4g0RTOuiTAz7ldLc?e=egTyGK)|
| CU-15 | Vídeo comercial — ThingsBoard | Navegación por las distintas vistas y paneles configurados en la plataforma ThingsBoard. | Visualización centralizada de telemetrías actuales, históricos, conectividad Wi-Fi, baterías, OTAs y comunicación bidireccional. | 00:00–00:33 | Sí: telemetrías actuales, histórico de telemetrías y de eventos (caídas, puerta, inundación y voz), vista de Wi-Fi (red conectada y potencia), vista de batería restante por nodo, vista de OTAs y vista de comunicación bidireccional. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQA5yW8yUu7-Sa7ehWwr7_0iAW3wxjf3gnz5y9NA5v_7UwE?e=z94QyC) |
| CU-16 | Vídeo técnico — ThingsBoard | Recorrido técnico por la configuración de la plataforma: dispositivos, paneles, cadenas de reglas de alarmas leves y graves, atributos compartidos para OTA y RPC. | Se entiende cómo se organizan los datos de los seis nodos, cómo se generan los avisos hacia Telegram y cómo se lanzan las actualizaciones remotas y las órdenes bidireccionales. |00:00 - 05:00 | Sí: paneles de monitorización, cadenas de reglas, atributos de OTA y controles de comunicación bidireccional. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQCPzBMUP74cSZGOJBbLIz2VAWoTs_TAN4l2W43DjPVig3k?e=iH0UO8) |

## 8. EVIDENCIAS sobre implementación de los retos de la asignatura

| Funcionalidad | ¿Implementado? | Descripción / evidencia |
| :--- | :---: | :--- |
| Sensores | Sí | Pmod HYGRO, iAQ-Core y LDR en Central, MPU6050 en Caídas, Grove Water Sensor en Inundación, contacto magnético en Puerta y Pmod MIC3 en Voz. Se incluye medición de batería según el nodo. |
| Actuadores | Sí | Servo y LED de estado en el Pastillero. Las pantallas OLED de Central y Pastillero proporcionan información local. |
| Plataforma IoT | Sí | Los seis nodos intercambian telemetría y parámetros con ThingsBoard por MQTT. |
| ↳ Paneles de monitorización de datos | Sí | Panel principal, históricos, estado de Wi‑Fi, baterías y alarmas. Evidencias en el apartado 8.2. |
| ↳ Alarmas y reglas | Sí | Cadenas de reglas para alarmas leves y graves en ThingsBoard. Evidencias en el apartado 8.2. |
| Punto de acceso para configurar Wi‑Fi u otros parámetros | Sí | Central mantiene un SoftAP y un portal web para configurar su conexión y dejar credenciales pendientes para los nodos compatibles. Véase el apartado 8.1. |
| Telegram unidireccional | Sí | El bot envía avisos automáticos de los nodos cuando se activan sus reglas de alarma en ThingsBoard. Véase el apartado 8.3. |
| Telegram bidireccional | Sí | El usuario envía /estado y el bot responde con las instrucciones para elegir un nodo o consultarlo mediante /info. Véase la captura del apartado 8.3. |
| Bluetooth | Sí | Los seis nodos incluyen un servidor BLE protegido con PIN para introducir la red Wi‑Fi, la contraseña y el token de ThingsBoard, cambiar el PIN y configurar el punto de acceso de respaldo. Central también puede recibir y dejar en cola las credenciales de un satélite para que las consulte al conectarse. Véase el apartado 8.1. |
| Actualización remota de firmware (OTA) | Sí | Cliente OTA en los seis firmwares. En el apartado 8.4 se distingue el mecanismo de activación que implementa cada nodo y el estado del rollback. |
| Estrategias de ahorro de consumo | Sí | Sueño profundo en Puerta e Inundación, sueño ligero cuando se cumplen las condiciones de cada nodo, y gestión de CPU, radio o actuadores según el caso. Véase el apartado 8.5. |


### 8.0. Trazabilidad de los retos en el código fuente


#### 8.0.1. Nodo Central (ESP32-WROOM-32)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | Mide temperatura, humedad, calidad del aire, luz y alimentación. Actualiza la OLED. | [`main/application/node_manager.c`](Codigos/VWRM-Central/main/application/node_manager.c), [`main/initialization/initialization.h`](Codigos/VWRM-Central/main/initialization/initialization.h) |
| Red / comunicaciones entre nodos | Modo estación y SoftAP. Aloja el buzón compartido y sirve actualizaciones de credenciales a los cinco satélites. | [`main/wifi/wifi.c`](Codigos/VWRM-Central/main/wifi/wifi.c) |
| IoT | Publica datos ambientales, luz y alimentación. Recibe atributos y RPC de ThingsBoard. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Central/main/thingsboard/thingsboard.c) |
| Paneles y reglas | Sus medidas se pueden consultar en la plataforma de monitorización. | [Figura 8.2](docs/img/thingsboard-historicos.png), [Figura 8.6](docs/img/thingsboard-alarmas.png) |
| Access Point | SoftAP y portal web de configuración del nodo central y los satélites. | [`main/wifi/wifi.c`](Codigos/VWRM-Central/main/wifi/wifi.c) |
| Telegram uni/bidireccional | Integración externa al firmware del nodo. Evidencias en el apartado 8.3. | [Figura 8.10](docs/img/telegram-menu.jpeg), [Figura 8.11](docs/img/telegram-info.jpeg) |
| OTA | Comprueba versión y URL al conectar y mediante RPC. También tiene una comprobación diaria. | [`main/application/node_manager.c`](Codigos/VWRM-Central/main/application/node_manager.c), [`main/ota/ota.c`](Codigos/VWRM-Central/main/ota/ota.c) |
| Bajo consumo | Perfil de CPU según fuente y atenuación o apagado de OLED en oscuridad sin avisos. | [`main/sensors/power_monitor.c`](Codigos/VWRM-Central/main/sensors/power_monitor.c), [`main/display/oled.c`](Codigos/VWRM-Central/main/display/oled.c) |
| Bluetooth | Servidor BLE protegido con PIN para configurar su conexión y dejar en el buzón las credenciales de los satélites. | [main/ble/ble.c](Codigos/VWRM-Central/main/ble/ble.c) |

#### 8.0.2. Nodo Caídas (ESP32-C3 SuperMini)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | MPU6050 por I²C. Adquiere aceleración y giro a 100 Hz. La medida de batería es opcional, desactivada por defecto. | [`main/mpu6050/mpu6050.h`](Codigos/VWRM-Caidas/main/mpu6050/mpu6050.h), [`main/fall_detection/fall_detector.c`](Codigos/VWRM-Caidas/main/fall_detection/fall_detector.c), [`main/Kconfig.projbuild`](Codigos/VWRM-Caidas/main/Kconfig.projbuild) |
| Red / comunicaciones entre nodos | Wi‑Fi en modo estación. Los avisos salen por ThingsBoard. Se almacenan en NVS mientras esperan el acuse MQTT. | [`main/wifi/wifi.c`](Codigos/VWRM-Caidas/main/wifi/wifi.c), [`main/fall_detection/fall_alerts.c`](Codigos/VWRM-Caidas/main/fall_detection/fall_alerts.c) |
| IoT | MQTT sobre TLS. Publica el identificador de evento, el pico de impacto y la quietud con QoS 1. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Caidas/main/thingsboard/thingsboard.c) |
| Paneles y reglas | La telemetría `caida_confirmada` permite asociar una alarma en ThingsBoard. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Caidas/main/thingsboard/thingsboard.c), [Figura 8.6](docs/img/thingsboard-alarmas.png) |
| Access Point | Cliente Wi‑Fi. Al obtener IP, recibe credenciales por Bluetooth o desde el buzón del Nodo Central. | [`main/wifi/wifi.c`](Codigos/VWRM-Caidas/main/wifi/wifi.c), [`main/mailbox/mailbox.c`](Codigos/VWRM-Caidas/main/mailbox/mailbox.c) |
| Telegram uni/bidireccional | Integración externa al firmware del nodo. Evidencias en el apartado 8.3. | [Figura 8.10](docs/img/telegram-menu.jpeg), [Figura 8.11](docs/img/telegram-info.jpeg) |
| OTA | Descarga HTTPS, validación de la imagen y comprobación del MPU6050 antes de confirmar el arranque. | [`main/ota/ota.c`](Codigos/VWRM-Caidas/main/ota/ota.c) |
| Bajo consumo | Sueño ligero automático, escalado de CPU e interrupción de movimiento del MPU6050. | [`main/power_management/power_management.c`](Codigos/VWRM-Caidas/main/power_management/power_management.c), [`main/fall_detection/fall_detector.c`](Codigos/VWRM-Caidas/main/fall_detection/fall_detector.c) |
| Bluetooth | Servidor BLE `VWRM_Caidas` protegido con PIN, activo mientras el nodo funciona. Permite introducir Wi‑Fi y token, cambiar el PIN y configurar el AP de respaldo. | [`main/ble/ble.c`](Codigos/VWRM-Caidas/main/ble/ble.c) |

#### 8.0.3. Nodo Inundación (ESP32-WROOM-32)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | Sensor Grove en GPIO27 y batería por ADC. Detecta transiciones entre seco y mojado. | [`main/flood_detection/flood_detector.h`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.h), [`main/flood_detection/flood_detector.c`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.c) |
| Red / comunicaciones entre nodos | Modo estación. Mantiene cambios pendientes en RTC para reintentarlos cuando vuelva a disponer de conexión. | [`main/wifi/wifi.c`](Codigos/VWRM-Inundacion/main/wifi/wifi.c), [`main/flood_detection/flood_detector.c`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.c) |
| IoT | Publica por MQTT el estado del agua y de batería. Confirma los cambios al recibir el acuse MQTT. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Inundacion/main/thingsboard/thingsboard.c) |
| Paneles y reglas | El estado se publica en el campo `inundacion` para su uso en paneles y reglas. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Inundacion/main/thingsboard/thingsboard.c), [Figura 8.6](docs/img/thingsboard-alarmas.png) |
| Access Point | Cliente de la red principal o de un AP alternativo configurado. Recibe credenciales por Bluetooth o desde el buzón del Nodo Central. | [`main/wifi/wifi.c`](Codigos/VWRM-Inundacion/main/wifi/wifi.c), [`main/mailbox/mailbox.c`](Codigos/VWRM-Inundacion/main/mailbox/mailbox.c) |
| Telegram uni/bidireccional | Integración externa al firmware del nodo. Evidencias en el apartado 8.3. | [Figura 8.10](docs/img/telegram-menu.jpeg), [Figura 8.11](docs/img/telegram-info.jpeg) |
| OTA | Procesa automáticamente versión y URL compartidas al conectarse o al recibir una actualización de atributos. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Inundacion/main/thingsboard/thingsboard.c), [`main/ota/ota.c`](Codigos/VWRM-Inundacion/main/ota/ota.c) |
| Bajo consumo | Sueño profundo con despertar por GPIO27 en seco, temporizador de 30 s si queda un cambio pendiente o sigue el seguimiento de agua y despertar periódico para consultar el buzón del Central. | [`main/flood_detection/flood_detector.c`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.c) |
| Bluetooth | Servidor BLE `VWRM_Inundacion` protegido con PIN. Se activa al conectar la alimentación y se apaga antes de entrar en sueño profundo. Permite introducir Wi‑Fi y token, cambiar el PIN y configurar el AP de respaldo. | [`main/ble/ble.c`](Codigos/VWRM-Inundacion/main/ble/ble.c) |

#### 8.0.4. Nodo Puerta (ESP32-C3 SuperMini)


| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | Contacto magnético en GPIO4 y medición de batería por ADC. | [`main/door/door.h`](Codigos/VWRM-Puerta/main/door/door.h), [`main/door/door.c`](Codigos/VWRM-Puerta/main/door/door.c) |
| Red / comunicaciones entre nodos | Consulta y confirma credenciales en el buzón de Central. Con el router caído intenta el SoftAP de Central en modo estación. | [`main/wifi/wifi.h`](Codigos/VWRM-Puerta/main/wifi/wifi.h), [`main/mailbox/mailbox.h`](Codigos/VWRM-Puerta/main/mailbox/mailbox.h) |
| IoT | Arranca MQTT por la red principal y publica apertura, franja nocturna y batería. | [`main/thingsboard/thingsboard.h`](Codigos/VWRM-Puerta/main/thingsboard/thingsboard.h) |
| Paneles y reglas | El estado `puerta` y la marca `horario_nocturno` están disponibles para las reglas de ThingsBoard. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Puerta/main/thingsboard/thingsboard.c), [Figura 8.6](docs/img/thingsboard-alarmas.png) |
| Access Point | Utiliza como cliente el SoftAP de Central. El servidor de configuración local opcional de Puerta está desactivado en el ZIP. | [`main/wifi/wifi.c`](Codigos/VWRM-Puerta/main/wifi/wifi.c), [`sdkconfig`](Codigos/VWRM-Puerta/sdkconfig.defaults) |
| Telegram uni/bidireccional | Integración externa al firmware del nodo. Evidencias en el apartado 8.3. | [Figura 8.10](docs/img/telegram-menu.jpeg), [Figura 8.11](docs/img/telegram-info.jpeg) |
| OTA | Usa atributos propios del nodo y responde al RPC `start_ota` cuando MQTT está conectado. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Puerta/main/thingsboard/thingsboard.c), [`main/ota/ota.c`](Codigos/VWRM-Puerta/main/ota/ota.c)|
| Bajo consumo | Sueño profundo al cerrar, con despertar por apertura o cada 60 min para revisar credenciales. | [`main/door/door.c`](Codigos/VWRM-Puerta/main/door/door.c),  [`sdkconfig`](Codigos/VWRM-Puerta/sdkconfig.defaults) |
| Bluetooth | Servidor BLE `VWRM_Puerta` protegido con PIN. El nodo espera a que termine una sesión BLE activa antes de volver a sueño profundo. Permite introducir Wi‑Fi y token, cambiar el PIN y configurar el AP de respaldo. | [`main/ble/ble.c`](Codigos/VWRM-Puerta/main/ble/ble.c) |
#### 8.0.5. Nodo Voz (ESP32-WROOM-32)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | Captura audio digital con Pmod MIC3. El reconocimiento se ejecuta en el nodo. | [`main/voice/voice.c`](Codigos/VWRM-Voz/main/voice/voice.c), [`main/voice/voice_recognition.c`](Codigos/VWRM-Voz/main/voice/voice_recognition.c) |
| Red / comunicaciones entre nodos | Wi‑Fi en modo estación. Los eventos de voz se envían a través de ThingsBoard. | [`main/wifi/wifi.c`](Codigos/VWRM-Voz/main/wifi/wifi.c), [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Voz/main/thingsboard/thingsboard.c) |
| IoT | Publica por MQTT eventos de ayuda y recordatorio y telemetría de Wi‑Fi. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Voz/main/thingsboard/thingsboard.c) |
| Paneles y reglas | Los campos `evento` y `peticion_ayuda` están disponibles en ThingsBoard para monitorización y reglas. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Voz/main/thingsboard/thingsboard.c), [Figura 8.6](docs/img/thingsboard-alarmas.png) |
| Access Point | Cliente Wi‑Fi. Recibe credenciales por Bluetooth o desde el buzón del Nodo Central. | [`main/wifi/wifi.c`](Codigos/VWRM-Voz/main/wifi/wifi.c), [`main/mailbox/mailbox.c`](Codigos/VWRM-Voz/main/mailbox/mailbox.c) |
| Telegram uni/bidireccional | Integración externa al firmware del nodo. Evidencias en el apartado 8.3. | [Figura 8.10](docs/img/telegram-menu.jpeg), [Figura 8.11](docs/img/telegram-info.jpeg) |
| OTA | Lee versión y URL de ThingsBoard. La instalación puede aplazarse mientras haya una toma pendiente. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Voz/main/thingsboard/thingsboard.c), [`main/ota/ota.c`](Codigos/VWRM-Voz/main/ota/ota.c) |
| Bajo consumo | CPU entre 40 y 80 MHz, sueño ligero automático cuando el sistema puede entrar en reposo y ahorro de radio Wi‑Fi. | [`main/power_management/power_management.c`](Codigos/VWRM-Voz/main/power_management/power_management.c), [`sdkconfig.defaults`](Codigos/VWRM-Voz/sdkconfig.defaults) |
| Bluetooth | Servidor BLE `VWRM_Voz` protegido con PIN, activo mientras el nodo funciona. Permite introducir Wi‑Fi y token, cambiar el PIN y configurar el AP de respaldo. | [`main/ble/ble.c`](Codigos/VWRM-Voz/main/ble/ble.c) |

#### 8.0.6. Nodo Pastillero (ESP32-C3 SuperMini)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores y actuadores | Pulsador de confirmación y medida de batería. El servo dispensa y la OLED y el LED indican el estado. | [`main/button/button.c`](Codigos/VWRM-Pastillero/main/button/button.c), [`main/battery/battery.c`](Codigos/VWRM-Pastillero/main/battery/battery.c), [`main/pill_dispenser/pill_dispenser.c`](Codigos/VWRM-Pastillero/main/pill_dispenser/pill_dispenser.c) |
| Red / comunicaciones entre nodos | Cliente del buzón de Central mediante descubrimiento UDP y consulta HTTP. Usa su AP de respaldo si falla la red principal. | [`main/mailbox/mailbox.c`](Codigos/VWRM-Pastillero/main/mailbox/mailbox.c), [`main/wifi/wifi.c`](Codigos/VWRM-Pastillero/main/wifi/wifi.c) |
| IoT | MQTT para telemetría, atributos y RPC. Sincroniza su hora por SNTP. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Pastillero/main/thingsboard/thingsboard.c), [`main/wifi/wifi.c`](Codigos/VWRM-Pastillero/main/wifi/wifi.c) |
| Paneles y reglas | La plataforma puede mostrar tomas, dosis, batería y estado. El código recibe RPC como `dispensar` y `confirmar`. | [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Pastillero/main/thingsboard/thingsboard.c), [Figura 8.7](docs/img/thingsboard-comunicacion-bidireccional.png) |
| Access Point | Estación en la red principal o en el SoftAP de Central. El aprovisionamiento local también puede hacerse por BLE. | [`main/wifi/wifi.c`](Codigos/VWRM-Pastillero/main/wifi/wifi.c), [`main/ble/ble.c`](Codigos/VWRM-Pastillero/main/ble/ble.c) |
| Telegram uni/bidireccional | Integración externa al firmware del nodo. Evidencias en el apartado 8.3. | [Figura 8.10](docs/img/telegram-menu.jpeg), [Figura 8.11](docs/img/telegram-info.jpeg) |
| OTA | Cliente OTA con particiones alternas, certificado y rollback configurado. | [`main/ota/ota.c`](Codigos/VWRM-Pastillero/main/ota/ota.c), [`partitions.csv`](Codigos/VWRM-Pastillero/partitions.csv), [`main/server_certs/ca_cert.pem`](Codigos/VWRM-Pastillero/main/server_certs/ca_cert.pem), [`sdkconfig.defaults`](Codigos/VWRM-Pastillero/sdkconfig.defaults) |
| Bajo consumo | Ahorro de radio Wi‑Fi, apagado automático de BLE y PWM del servo a cero en reposo. | [`main/wifi/wifi.c`](Codigos/VWRM-Pastillero/main/wifi/wifi.c), [`main/ble/ble.c`](Codigos/VWRM-Pastillero/main/ble/ble.c), [`main/servo/servo.c`](Codigos/VWRM-Pastillero/main/servo/servo.c) |
| Bluetooth | Servidor BLE protegido con PIN. Se apaga a los 5 min si la red principal está disponible y el teléfono desconectado. Se reactiva con una pulsación de 3 s o al perder la red principal. | [`main/ble/ble.c`](Codigos/VWRM-Pastillero/main/ble/ble.c) |

### 8.1. Punto de acceso y configuración

Central funciona en modo **AP + estación**. Su SoftAP se llama `VWRM_Central_AP` por defecto y permite abrir el portal de configuración del Central desde el navegador en `192.168.4.1`. También se puede acceder a su portal si el navegador y Central están en la misma red Wi‑Fi.

El portal permite ajustar la conexión Wi‑Fi y el acceso a ThingsBoard de Central y dejar pendientes los parámetros de los satélites compatibles. Los cinco satélites recuperan sus credenciales en el buzón HTTP de Central y confirman cuando las han guardado. Los satélites dormidos recogen la configuración cuando despiertan y vuelven a establecer una conexión. Si falla el router, los satélites pueden conectarse al SoftAP de Central para consultar el buzón. La comunicación MQTT con la nube utiliza la red principal.


El aprovisionamiento inicial puede hacerse por BLE con los módulos de cada nodo. En Central, BLE sirve además para dejar credenciales de satélites en el mismo buzón.

### 8.2. Plataforma IoT: paneles y reglas

Los nodos publican en ThingsBoard medidas y eventos por MQTT. Los paneles permiten consultar valores actuales e históricos, conectividad, estado de batería y alarmas. Las cadenas de reglas de la plataforma procesan los datos para generar avisos leves y graves. Cuando el firmware del nodo ofrece una operación remota, los controles de ThingsBoard pueden enviarle una orden mediante RPC.

![Vista de inicio del panel de monitorización en ThingsBoard.](docs/img/thingsboard-inicio.png)

*Figura 8.1. Vista de inicio del panel de monitorización en ThingsBoard.*

![Consulta de las series históricas de telemetría.](docs/img/thingsboard-historicos.png)

*Figura 8.2. Consulta de las series históricas de telemetría.*

![Vista de diagnóstico de la conectividad Wi‑Fi de los nodos.](docs/img/thingsboard-wifi.png)

*Figura 8.3. Vista de diagnóstico de la conectividad Wi‑Fi de los nodos.*

![Panel de gestión de actualizaciones remotas de firmware.](docs/img/thingsboard-ota.png)

*Figura 8.4. Panel de gestión de actualizaciones remotas de firmware.*

![Vista del estado de las baterías.](docs/img/thingsboard-baterias.png)

*Figura 8.5. Vista del estado de las baterías.*

![Panel de alarmas de ThingsBoard.](docs/img/thingsboard-alarmas.png)

*Figura 8.6. Panel de alarmas de ThingsBoard.*

![Controles de comunicación bidireccional de la plataforma.](docs/img/thingsboard-comunicacion-bidireccional.png)

*Figura 8.7. Controles de comunicación bidireccional de la plataforma.*

![Cadena de reglas para alarmas leves.](docs/img/reglas-alarmas-leves.png)

*Figura 8.8. Cadena de reglas para alarmas leves.*

![Cadena de reglas para alarmas graves.](docs/img/reglas-alarmas-graves.png)

*Figura 8.9. Cadena de reglas para alarmas graves.*

### 8.3. Telegram

Telegram se integra con la plataforma ThingsBoard. La captura muestra las dos formas de comunicación.

- **Unidireccional.** El usuario recibe avisos automáticos de batería baja y batería crítica del nodo Pastillero.
- **Bidireccional.** El usuario escribe `/estado` y el bot responde pidiendo que elija un nodo o escriba `/info` seguido de su nombre.

![Menú del bot de Telegram.](docs/img/telegram-menu.jpeg)

*Figura 8.10. Menú del bot de Telegram.*

![Vista de información del bot de Telegram.](docs/img/telegram-info.jpeg)

*Figura 8.11. Vista de información del bot de Telegram.*

### 8.4. Actualización remota del firmware (OTA)

ThingsBoard comunica la versión objetivo y la URL del binario mediante atributos compartidos. El nodo descarga el binario desde GitLab ETSISI por HTTPS y lo instala en una de las dos particiones OTA alternas. Los enlaces son los indicados en la documentación de la entrega. La recepción de atributos, la disponibilidad de RPC y la validación tras reiniciar dependen del nodo.

#### 8.4.1. Nodo Central (ESP32-WROOM-32)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI, con URL compartida por ThingsBoard. |
| URL o repositorio del firmware | [Binario de Central](https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/central/app-template.bin) |
| Protocolo de descarga | HTTPS para la URL documentada. |
| Actualización automática periódica | Sí |
| Frecuencia u horario de comprobación | Cada día a las 23:59, hora local, con reloj válido y conexión MQTT. |
| Actualización automática por evento | Al conectar a MQTT o al recibir atributos de destino actualizados. |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | RPC `start_ota` para solicitar los atributos. También se pueden actualizar la versión y la URL en ThingsBoard. |
| Control de versiones | Compara la versión instalada con `targetFwVer` y usa `targetFwUrl` para descargar si corresponde. |

**Política de actualización.** Solicita los atributos de ThingsBoard y descarga si la versión objetivo es distinta y la URL es válida. El firmware contiene una comprobación del estado de la imagen al iniciar.

**Evidencia en el código.** [`main/ota/ota.c`](Codigos/VWRM-Central/main/ota/ota.c), [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Central/main/thingsboard/thingsboard.c), [`partitions.csv`](Codigos/VWRM-Central/partitions.csv).


#### 8.4.2. Nodo Caídas (ESP32-C3 SuperMini)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI, con URL compartida por ThingsBoard. |
| URL o repositorio del firmware | [Binario de Caídas](https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/caida/SBC26-M01-Caida.bin) |
| Protocolo de descarga | HTTPS para la URL documentada. |
| Actualización automática periódica | No |
| Frecuencia u horario de comprobación | Al establecer la sesión MQTT. |
| Actualización automática por evento | Al conectar a MQTT o al recibir atributos de destino actualizados. |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | RPC `actualizar` para solicitar los atributos. También se pueden actualizar la versión y la URL en ThingsBoard. |
| Control de versiones | Compara la versión instalada con `targetFwVer` y usa `targetFwUrl` para descargar si corresponde. |

**Política de actualización.** Exige HTTPS y comprueba el nombre del proyecto y la versión de la imagen antes de instalar. A los 20 s del arranque comprueba que el MPU6050 funciona para confirmar la imagen. Si falla la validación, revierte a la versión anterior.

**Evidencia en el código.** [`main/ota/ota.c`](Codigos/VWRM-Caidas/main/ota/ota.c), [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Caidas/main/thingsboard/thingsboard.c), [`partitions.csv`](Codigos/VWRM-Caidas/partitions.csv).

#### 8.4.3. Nodo Inundación (ESP32-WROOM-32)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI, con URL compartida por ThingsBoard. |
| URL o repositorio del firmware | [Binario de Inundación](https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/inundacion/app-template.bin) |
| Protocolo de descarga | HTTPS para la URL documentada. |
| Actualización automática periódica | No |
| Frecuencia u horario de comprobación | Cuando conecta a MQTT durante su ciclo activo. |
| Actualización automática por evento | Al conectar a MQTT o al recibir atributos de destino actualizados. |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | Cambiar la versión y la URL en ThingsBoard. El nodo aplica los atributos cuando se conecta durante su ciclo activo. |
| Control de versiones | Compara la versión instalada con `targetFwVer` y usa `targetFwUrl` para descargar si corresponde. |

**Política de actualización.** Cuando el nodo está despierto, descarga la versión distinta que indiquen los atributos. La tarea que supervisa el agua aplaza su entrada en sueño profundo mientras hay una actualización activa.

**Evidencia en el código.** [`main/ota/ota.c`](Codigos/VWRM-Inundacion/main/ota/ota.c), [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Inundacion/main/thingsboard/thingsboard.c), [`partitions.csv`](Codigos/VWRM-Inundacion/partitions.csv).

#### 8.4.4. Nodo Puerta (ESP32-C3 SuperMini)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI, con URL compartida por ThingsBoard. |
| URL o repositorio del firmware | [Binario de Puerta](https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/puerta/app-template.bin) |
| Protocolo de descarga | HTTPS para la URL documentada. |
| Actualización automática periódica | No |
| Frecuencia u horario de comprobación | Al conectar a MQTT en la red principal durante el ciclo activo. |
| Actualización automática por evento | Al conectar a MQTT por la red principal o al recibir atributos de destino actualizados. |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | RPC `start_ota` para solicitar los atributos. También se pueden actualizar la versión y la URL en ThingsBoard. |
| Control de versiones | Compara la versión instalada con `targetFwVer_puerta` y usa `targetFwUrl_puerta` para descargar si corresponde. |

**Política de actualización.** Solo puede consultar los atributos cuando alcanza ThingsBoard por la red principal. El temporizador de 60 min corresponde al despertar de Puerta, que también puede activarse al abrirla.

**Evidencia en el código.** [`main/ota/ota.c`](Codigos/VWRM-Puerta/main/ota/ota.c), [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Puerta/main/thingsboard/thingsboard.c), [`partitions.csv`](Codigos/VWRM-Puerta/partitions.csv).

#### 8.4.5. Nodo Voz (ESP32-WROOM-32)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI, con URL compartida por ThingsBoard. |
| URL o repositorio del firmware | [Binario de Voz](https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/voz/app-template.bin) |
| Protocolo de descarga | HTTPS para la URL documentada. |
| Actualización automática periódica | No |
| Frecuencia u horario de comprobación | Al establecer la sesión MQTT. Si una toma impide la OTA, reevalúa a los 30 s. |
| Actualización automática por evento | Al conectar a MQTT o al recibir atributos de destino actualizados. |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | RPC `actualizar` o `start_ota` para solicitar los atributos. También se pueden actualizar la versión y la URL en ThingsBoard. |
| Control de versiones | Compara la versión instalada con `targetFwVer` y usa `targetFwUrl` para descargar si corresponde. |

**Política de actualización.** Aplaza la OTA si hay una toma pendiente. La configuración habilita rollback y programa la confirmación de la nueva imagen a los 20 s del arranque.

**Evidencia en el código.** [`main/ota/ota.c`](Codigos/VWRM-Voz/main/ota/ota.c), [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Voz/main/thingsboard/thingsboard.c), [`partitions.csv`](Codigos/VWRM-Voz/partitions.csv).

#### 8.4.6. Nodo Pastillero (ESP32-C3 SuperMini)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI, con URL compartida por ThingsBoard. |
| URL o repositorio del firmware | [Binario de Pastillero](https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/blob/main/pastillero/SBC26-M01-Pastillero.bin) |
| Protocolo de descarga | HTTPS para la URL documentada. |
| Actualización automática periódica | No |
| Frecuencia u horario de comprobación | Al establecer la sesión MQTT en la red principal. |
| Actualización automática por evento | Al conectar a MQTT o al recibir atributos de destino actualizados. |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | RPC `actualizar` o `start_ota` para solicitar los atributos. También se pueden actualizar la versión y la URL en ThingsBoard. |
| Control de versiones | Compara la versión instalada con `targetFwVer` y usa `targetFwUrl` para descargar si corresponde. |

**Política de actualización.** Si el dispensador está ocupado con una toma, se pospone la instalación hasta otra solicitud o recepción de los atributos. La OLED muestra avance o error. El rollback está habilitado y la confirmación se programa a los 20 s del arranque.

**Evidencia en el código.** [`main/ota/ota.c`](Codigos/VWRM-Pastillero/main/ota/ota.c), [`main/thingsboard/thingsboard.c`](Codigos/VWRM-Pastillero/main/thingsboard/thingsboard.c), [`partitions.csv`](Codigos/VWRM-Pastillero/partitions.csv).

### 8.5. Política de ahorro energético

Los tiempos indicados son valores configurados en el firmware entregado. 

#### 8.5.1. Nodo Central (ESP32-WROOM-32)

En red eléctrica, la CPU trabaja entre 80 y 160 MHz. Con batería se limita a 80 MHz y el sueño ligero solo se habilita si el SoftAP está inactivo. Si la luz baja del 10 %, la OLED se atenúa a los 30 s y se apaga a los 10 min si no hay avisos. En batería también puede atenuarse sin esperar a que oscurezca.

**Evidencia en el código.** [`main/sensors/power_monitor.c`](Codigos/VWRM-Central/main/sensors/power_monitor.c), [`main/display/oled.c`](Codigos/VWRM-Central/main/display/oled.c), [`main/initialization/initialization.h`](Codigos/VWRM-Central/main/initialization/initialization.h).


#### 8.5.2. Nodo Caídas (ESP32-C3 SuperMini)

CPU entre 40 y 80 MHz y sueño ligero automático cuando las tareas y la radio lo permiten. El MPU6050 sigue muestreando a 100 Hz y despierta al procesador por su interrupción de movimiento. En captura activa se consulta la FIFO cada 50 ms. 

**Evidencia en el código.** [`main/power_management/power_management.c`](Codigos/VWRM-Caidas/main/power_management/power_management.c), [`main/fall_detection/fall_detector.c`](Codigos/VWRM-Caidas/main/fall_detection/fall_detector.c), [`main/Kconfig.projbuild`](Codigos/VWRM-Caidas/main/Kconfig.projbuild).


#### 8.5.3. Nodo Inundación (ESP32-WROOM-32)

En reposo entra en sueño profundo. Con el sensor seco puede despertar al recibir una señal de agua en GPIO27. Si hay agua, seguimiento pendiente o cambios pendientes de publicar, activa un temporizador de 30 s. La memoria RTC conserva el estado entre despertares.

**Evidencia en el código.** [`main/flood_detection/flood_detector.c`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.c).

#### 8.5.4. Nodo Puerta (ESP32-C3 SuperMini)

Espera a que la puerta se cierre y a que termine una sesión BLE activa antes de volver a sueño profundo. Despierta al abrirse el contacto o, con el valor entregado, al llegar el temporizador de 60 min para revisar credenciales.

**Evidencia en el código.** [`main/door/door.c`](Codigos/VWRM-Puerta/main/door/door.c),  [`sdkconfig`](Codigos/VWRM-Puerta/sdkconfig.defaults).

#### 8.5.5. Nodo Voz (ESP32-WROOM-32)

Aplica escalado de CPU entre 40 y 80 MHz, sueño ligero automático cuando es posible y ahorro de radio Wi‑Fi. Durante la actualización OTA se inhibe temporalmente el sueño ligero.

**Evidencia en el código.** [`main/power_management/power_management.c`](Codigos/VWRM-Voz/main/power_management/power_management.c), [`main/ota/ota.c`](Codigos/VWRM-Voz/main/ota/ota.c), [`sdkconfig.defaults`](Codigos/VWRM-Voz/sdkconfig.defaults).

#### 8.5.6. Nodo Pastillero (ESP32-C3 SuperMini)

Mantiene el reloj y la programación de tomas. Usa ahorro de radio `WIFI_PS_MIN_MODEM` y, con la red principal disponible y el teléfono desconectado, apaga BLE tras 5 min. Puede reactivarlo mediante una pulsación de 3 s o al perder la red principal. Tras mover el mecanismo, deja la señal PWM del servo a cero.

**Evidencia en el código.** [`main/wifi/wifi.c`](Codigos/VWRM-Pastillero/main/wifi/wifi.c), [`main/ble/ble.c`](Codigos/VWRM-Pastillero/main/ble/ble.c), [`main/servo/servo.c`](Codigos/VWRM-Pastillero/main/servo/servo.c), [`sdkconfig.defaults`](Codigos/VWRM-Pastillero/sdkconfig.defaults).


## 9. Limitaciones y aspectos de mejora

En este apartado recogemos las posibles mejoras planteadas por el grupo **SBC26-M01**, así como el *feedback* recibido durante el cuatrimestre y en la presentación final tanto por los profesores de la asignatura (**Bernardo** y **Vicente**) como por el profesor invitado **Christian (ZHAW)**.

| Limitación / mejora | Impacto | Mejora propuesta | Propuesto por |
| :--- | :--- | :--- | :--- |
| **Tamaño de los nodos** | Las dimensiones actuales dificultan una integración aún más discreta y cómoda en el entorno del residente y en estancias reducidas. | **Miniaturizar cada nodo**, optimizando el diseño electrónico y las carcasas para reducir su volumen final. | Bernardo, Vicente y Grupo SBC26-M01 |
| **Punto único de fallo en modo emergencia** | Ante una caída de Wi-Fi o electricidad, el nodo central asume el rol de maestro liderando, orquestando y almacenando toda la información. Si ese nodo también cae, ningún otro toma el relevo y se produce una **caída total del sistema**. | Implementar una **elección dinámica de maestro por prioridades**: si en una situación de emergencia el nodo de mayor prioridad está caído, el siguiente nodo disponible con mayor prioridad pasa a actuar automáticamente como maestro. | Christian (ZHAW) |
| **Evolución del pastillero autónomo** | Actualmente el pastillero (de **hasta 10 pisos de alto**, con orden y hora configurables por el cuidador, alertas, ajuste remoto de pautas, aviso por LED y confirmación de toma mediante botón) opera de forma autónoma, sin funcionalidades avanzadas como la verificación de la carga por NFC/QR. | **Pasar de un pastillero autónomo a uno inteligente**. | Christian (ZHAW) |
| **Comunicación en contingencias con `ESP-NOW`** | `ESP-NOW` se propuso ya en el anteproyecto, pero al no haberse impartido en la asignatura se optó por cubrir la rúbrica con Bluetooth y los modos de Wi-Fi (`APSTA`) vistos en clase. | Incorporar **`ESP-NOW`** como canal de comunicación durante caídas de Wi-Fi o electricidad para lograr un intercambio directo y de bajo consumo entre nodos sin depender de un punto de acceso. | Grupo SBC26-M01, Bernardo y Vicente |
| **Algoritmo de detección de caídas** | Actualmente detecta la mayoría de **caídas bruscas**, pero presenta varios **falsos positivos y falsos negativos**. Además, tal como señaló Vicente en la presentación, muchas caídas no son bruscas sino progresivas (resbalarse lentamente). | Perfeccionar el algoritmo para detectar también caídas lentas y reducir errores, o complementarlo con **cámaras y procesamiento de postura**, respetando siempre la privacidad al procesar únicamente la postura y nunca imágenes identificables. | Bernardo, Vicente y Grupo SBC26-M01 |
| **Algoritmo de detección de voz y avisos sonoros** | El nodo detecta el comando mediante su duración y nivel en decibelios. Como ventaja potencial (**aún no probada**) sería válido para cualquier idioma al no procesar lenguaje, pero es susceptible a **falsos positivos**. | Incorporar **procesamiento del idioma/habla** y un algoritmo más fiable. Además, añadir un **módulo reproductor de audio** con mensajes pregrabados para emitir indicaciones o acompañamiento al residente ante una emergencia. | Grupo SBC26-M01, Bernardo y Vicente |
| **Conmutación automática a pilas de emergencia** | En caso de apagón eléctrico, todos los nodos conectados a la electricidad de la residencia se apagan, lo que obliga a **abrirlos y encender las pilas de emergencia manualmente**. | Implementar **un *switch* automático** mediante **diodos Schottky** o un **relé** para que, cuando se caiga la electricidad, los nodos pasen **automáticamente** a alimentarse con las pilas de emergencia. | Grupo SBC26-M01 |
| **Ahorro energético al pasar a pilas** | Cuando los nodos que iban conectados a la electricidad pasan a alimentarse por pilas, **siguen actuando como si estuviesen conectados a la red eléctrica**, lo que provoca un mayor gasto energético y una menor duración de las pilas. | Implementar un **modo de ahorro de energía** en esos nodos que se active al detectar la alimentación por pilas para reducir el consumo y alargar su autonomía. | Grupo SBC26-M01 |

## 10. Coste y dedicación reales

### 10.1. Coste en materiales

| Componente | Cantidad | Origen | Coste unitario real (€) | Importe pagado (€) | Reposición estimada (€) |
| :--- | ---: | :--- | ---: | ---: | ---: |
| ESP32-WROOM-32 | 3 | Inventario SBC (2) / Sergio Contreras Álvarez (1) | 5,90 € | 5,90 € | 17,70 € |
| ESP32-C3 SuperMini | 3 | Jorge Sánchez Campelo | 3,40 € | 0,00 € | 10,20 € |
| Pmod HYGRO (HDC1080) | 1 | Inventario SBC | 19,50 € | 0,00 € | 19,50 € |
| iAQ-Core P | 1 | Inventario SBC | 22,95 € | 0,00 € | 21,20 € |
| LDR (fotorresistencia) | 1 | Inventario SBC | 0,27 € | 0,00 € | 0,27 € |
| MPU6050 | 1 | Inventario SBC | 3,57 € | 0,00 € | 3,57 € |
| Sensor de agua Grove | 1 | Inventario SBC | 3,94 € | 0,00 € | 3,94 € |
| Sensor magnético | 1 | Inventario SBC | 2,00 € | 0,00 € | 2,00 € |
| Pmod MIC3 | 1 | Inventario SBC | 20,00 € | 0,00 € | 20,00 € |
| Pantalla OLED | 2 | Inventario SBC | 23,50 € | 0,00 € | 47,00 € |
| Servomotor | 1 | Jorge Sánchez Campelo | 2,15 € | 0,00 € | 2,15 € |
| Pulsador | 1 | Jorge Sánchez Campelo | 0,20 € | 0,00 € | 0,20 € |
| LED | 1 | Inventario SBC | 0,10 € | 0,00 € | 0,10 € |
| Protoboard pequeña | 1 | Sergio Contreras Álvarez | 2,36 € | 0,00 € | 2,36 € |
| Resistencia 10 kΩ | 1 | Jorge Sánchez Campelo | 0,05 € | 0,00 € | 0,05 € |
| Resistencia 100 kΩ | 12 | Jorge Sánchez Campelo | 0,05 € | 0,00 € | 0,60 € |
| Condensador 100 nF | 6 | Jorge Sánchez Campelo | 0,10 € | 0,00 € | 0,60 € |
| Cables Dupont macho-hembra | ~ 50 | Inventario SBC / Sergio Contreras Álvarez / Jorge Sánchez Campelo | 0,06 € | 0,00 € | 3,00 € |
| Portapilas (pack de 4 pilas) | 5 | Grupo SBC26-M01 / Inventario SBC | 2,50 € | 12,50 € | 12,50 € |
| Pila recargable 1,2 V NiMH | 20 | Inventario SBC | 4,70 € | 9,40 € | 94,00 € |
| Batería pequeña 3 V | 1 | Inventario SBC | 10,00 € | 0,00 € | 10,00 € |
| Cable USB | 3 | Inventario SBC / Grupo SBC26-M01 | 2,00 € | 0,00 € | 6,00 € |
| Filamento PLA 1.75 mm | ~ 1 /1.5 kg | Grupo SBC26-M01 / Diego Pirajno Muñoz | 15,00 € / kg | 10,00 € | 22,50 € |
| Tornillos | ~ 30 | Inventario SBC / Yasser M'harek M'harek | 0,05 € | 0,00 € | 1,50 € |
| **Total** | | | | 0,00 € | 300,94 € |

### 10.2. Horas de trabajo reales (horas-persona)

#### 10.2.1. Desglose según tareas

| Alumno | Ideación y mejoras | Código | ThingsBoard | Impresión 3D | Documentación | Grabación y edición de vídeos | Total (h) |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Sergio Contreras Álvarez | | | | | | | |
| Yasser M'harek M'harek | | | | | | | |
| Diego Pirajno Muñoz | | | | | | | |
| Jorge Sánchez Campelo | | | | | | | |
| **Total** | | | | | | | |

#### 10.2.2. Desglose según modalidad y entorno de trabajo

| Alumno | Laboratorio | Laboratorios extra | Trabajo propio | Trabajo telemático | Total (h) |
| :--- | ---: | ---: | ---: | ---: | ---: |
| Sergio Contreras Álvarez | 22 | 5 | | 57 | |
| Yasser M'harek M'harek | 20 | 5 | | 57 | |
| Diego Pirajno Muñoz | 20| 5 | | 57 | |
| Jorge Sánchez Campelo | 20 | 5 | | 57 | |
| **Total** | 22 | 5 | | 57| |

## 11. Versiones de software y librerías utilizadas

**Versión del software:** ESP-IDF **5.3.1**. **IDE:** Espressif-IDE.  

### 11.1. Nodo Central

**Librerías utilizadas**

- **ESP-MQTT y cJSON** para telemetría, atributos y comandos de ThingsBoard. [`thingsboard.c`](Codigos/VWRM-Central/main/thingsboard/thingsboard.c)
- **ESP Wi-Fi, servidor HTTP y lwIP** para la conexión al router, el punto de acceso y el portal con el buzón de credenciales. [`wifi.c`](Codigos/VWRM-Central/main/wifi/wifi.c)
- **Bluedroid (BLE)** para el aprovisionamiento. [`ble.c`](Codigos/VWRM-Central/main/ble/ble.c)
- **Controlador I²C y SSD1306** para los sensores ambientales y la pantalla OLED. **ADC** para luz y alimentación. [`configuration.c`](Codigos/VWRM-Central/main/initialization/initialization.c), [`oled.c`](Codigos/VWRM-Central/main/display/oled.c), [`light_sensor.c`](Codigos/VWRM-Central/main/sensors/light_sensor.c), [`power_monitor.c`](Codigos/VWRM-Central/main/sensors/power_monitor.c)
- **FreeRTOS** para las tareas del nodo, **NVS y SPIFFS** para la inicialización de la memoria persistente y **ESP HTTPS OTA** para actualizar el firmware. [`node_manager.c`](Codigos/VWRM-Central/main/application/node_manager.c), [`configuration.c`](Codigos/VWRM-Central/main/initialization/initialization.c), [`ota.c`](Codigos/VWRM-Central/main/ota/ota.c)

### 11.2. Nodo Puerta

**Librerías utilizadas**

- **ESP-MQTT y cJSON** para comunicar el estado de la puerta y la batería a ThingsBoard. [`thingsboard.c`](Codigos/VWRM-Puerta/main/thingsboard/thingsboard.c)
- **ESP Wi-Fi** para la red principal y la conexión al punto de acceso de Central. **Cliente HTTP y lwIP** para consultar el buzón. [`wifi.c`](Codigos/VWRM-Puerta/main/wifi/wifi.c), [`mailbox.c`](Codigos/VWRM-Puerta/main/mailbox/mailbox.c)
- **Bluedroid (BLE)** para el aprovisionamiento. [`ble.c`](Codigos/VWRM-Puerta/main/ble/ble.c)
- **GPIO, ADC, FreeRTOS y ESP Sleep** para leer el contacto, medir la batería y gestionar el sueño profundo. [`door.c`](Codigos/VWRM-Puerta/main/door/door.c)
- **NVS, SPIFFS y ESP HTTPS OTA** para inicializar el almacenamiento y actualizar el firmware. [`configuration.c`](Codigos/VWRM-Puerta/main/initialization/initialization.c), [`ota.c`](Codigos/VWRM-Puerta/main/ota/ota.c)

### 11.3. Nodo Inundación

**Librerías utilizadas**

- **ESP-MQTT y cJSON** para publicar el estado del sensor de agua y la batería. [`thingsboard.c`](Codigos/VWRM-Inundacion/main/thingsboard/thingsboard.c)
- **ESP Wi-Fi, Bluedroid (BLE) y cliente HTTP** para la conexión de red y el buzón del Nodo Central. [`wifi.c`](Codigos/VWRM-Inundacion/main/wifi/wifi.c), [`ble.c`](Codigos/VWRM-Inundacion/main/ble/ble.c), [`mailbox.c`](Codigos/VWRM-Inundacion/main/mailbox/mailbox.c)
- **GPIO, RTC IO, ADC, FreeRTOS y ESP Sleep** para leer el sensor, medir la batería y programar el despertar del nodo. [`flood_detector.c`](Codigos/VWRM-Inundacion/main/flood_detection/flood_detector.c)
- **NVS y SPIFFS** para montar el sistema de archivos y guardar las credenciales y el PIN. [`wifi.c`](Codigos/VWRM-Inundacion/main/wifi/wifi.c), [`configuration.c`](Codigos/VWRM-Inundacion/main/initialization/initialization.c)
- **ESP HTTPS OTA** para actualizar el firmware. [`ota.c`](Codigos/VWRM-Inundacion/main/ota/ota.c)


### 11.4. Nodo Voz

**Librerías utilizadas**

- **Controlador I²S y FreeRTOS** para capturar audio del Pmod MIC3 y pasar los eventos entre tareas. **Módulo de reconocimiento de voz del proyecto** para clasificar los comandos. [`voice.c`](Codigos/VWRM-Voz/main/voice/voice.c), [`voice_recognition.c`](Codigos/VWRM-Voz/main/voice/voice_recognition.c)
- **ESP-MQTT y cJSON** para enviar los eventos de voz a ThingsBoard. [`thingsboard.c`](Codigos/VWRM-Voz/main/thingsboard/thingsboard.c)
- **ESP Wi-Fi, Bluedroid (BLE) y cliente HTTP** para la conexión de red y el buzón del Nodo Central. [`wifi.c`](Codigos/VWRM-Voz/main/wifi/wifi.c), [`ble.c`](Codigos/VWRM-Voz/main/ble/ble.c), [`mailbox.c`](Codigos/VWRM-Voz/main/mailbox/mailbox.c)
- **NVS y SPIFFS** para guardar los datos de reconocimiento y montar el sistema de archivos. [`voice.c`](Codigos/VWRM-Voz/main/voice/voice.c), [`configuration.c`](Codigos/VWRM-Voz/main/initialization/initialization.c)
- **ESP HTTPS OTA** para actualizar el firmware. [`ota.c`](Codigos/VWRM-Voz/main/ota/ota.c)

### 11.5. Nodo Pastillero

**Librerías utilizadas**

- **ESP-MQTT y cJSON** para la telemetría de las tomas y los comandos de ThingsBoard. [`thingsboard.c`](Codigos/VWRM-Pastillero/main/thingsboard/thingsboard.c)
- **ESP Wi-Fi, cliente HTTP y lwIP** para conectarse a la red y consultar el buzón. **Bluedroid (BLE)** para el aprovisionamiento. [`wifi.c`](Codigos/VWRM-Pastillero/main/wifi/wifi.c), [`mailbox.c`](Codigos/VWRM-Pastillero/main/mailbox/mailbox.c), [`ble.c`](Codigos/VWRM-Pastillero/main/ble/ble.c)
- **LEDC (PWM)** para accionar el servo y **SSD1306 por I²C** para la pantalla. [`servo.c`](Codigos/VWRM-Pastillero/main/servo/servo.c), [`oled.c`](Codigos/VWRM-Pastillero/main/oled/oled.c)
- **GPIO, ADC y FreeRTOS** para el pulsador, el LED, la lectura de la batería y la coordinación de la dispensación. [`button.c`](Codigos/VWRM-Pastillero/main/button/button.c), [`led.c`](Codigos/VWRM-Pastillero/main/led/led.c), [`battery.c`](Codigos/VWRM-Pastillero/main/battery/battery.c), [`pill_dispenser.c`](Codigos/VWRM-Pastillero/main/pill_dispenser/pill_dispenser.c)
- **NVS, SPIFFS y ESP HTTPS OTA** para la inicialización de la memoria, el almacenamiento local y las actualizaciones. [`initialization.c`](Codigos/VWRM-Pastillero/main/initialization/initialization.c), [`storage.c`](Codigos/VWRM-Pastillero/main/storage/storage.c), [`ota.c`](Codigos/VWRM-Pastillero/main/ota/ota.c)

### 11.6. Nodo Caídas

**Librerías utilizadas**

- **Controlador I²C y controlador MPU6050 del proyecto** para adquirir aceleración y giro. **GPIO y FreeRTOS** para gestionar la interrupción del sensor y las tareas de detección. [`mpu6050.c`](Codigos/VWRM-Caidas/main/mpu6050/mpu6050.c), [`fall_detector.c`](Codigos/VWRM-Caidas/main/fall_detection/fall_detector.c)
- **ESP-MQTT, cJSON y Mbed TLS** para enviar alertas a ThingsBoard por MQTT sobre TLS. [`thingsboard.c`](Codigos/VWRM-Caidas/main/thingsboard/thingsboard.c), [`main/CMakeLists.txt`](Codigos/VWRM-Caidas/main/CMakeLists.txt)
- **ESP Wi-Fi, Bluedroid (BLE) y cliente HTTP** para la conexión de red y el buzón del Nodo Central. [`wifi.c`](Codigos/VWRM-Caidas/main/wifi/wifi.c), [`ble.c`](Codigos/VWRM-Caidas/main/ble/ble.c), [`mailbox.c`](Codigos/VWRM-Caidas/main/mailbox/mailbox.c)
- **NVS y SPIFFS** para conservar alertas pendientes y montar el sistema de archivos. [`fall_alerts.c`](Codigos/VWRM-Caidas/main/fall_detection/fall_alerts.c), [`configuration.c`](Codigos/VWRM-Caidas/main/initialization/initialization.c)
- **ADC** para la medición opcional de batería y **ESP HTTPS OTA** para actualizar el firmware. [`battery.c`](Codigos/VWRM-Caidas/main/battery/battery.c), [`ota.c`](Codigos/VWRM-Caidas/main/ota/ota.c)
