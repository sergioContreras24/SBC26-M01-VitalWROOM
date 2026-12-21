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

(Incluir foto de los 6 nodos en un collage donde ponga el nombre de cada nodo debajo)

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
| Resistencia 10 kΩ | Electrohobby | RESISTENCIA10K | 1 | Circuito auxiliar (p. ej. divisor / *pull-down*) | Central | [Electrohobby](https://www.electrohobby.es/resistencia-fija/610-resistencia-10k.html) |
| Resistencia 100 kΩ | Electrohobby | RKIT600 | 12 | Acondicionamiento / divisor de tensión (2 por nodo) | Todos (6) | [Electrohobby](https://www.electrohobby.es/resistencia-fija/376-kit-resistencias.html) |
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
| CU-02 | **Vídeo general técnico** | | | | | [Ver vídeo](URL_GENERAL_TECNICO) |
| CU-03 | Vídeo comercial — Nodo central | Puesta en marcha y consulta de las telemetrías y alertas vinculadas al nodo central. | Visualización correcta de las telemetrías actuales, su vista en Telegram y los avisos relacionados con el nodo. | 00:00–00:24 | Sí: aspecto físico del nodo, ubicación de conexión, telemetrías actuales, vista de telemetrías en Telegram y avisos de Telegram de este nodo. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQC_v3tKJ5P4Q6DPwduyk6MyAcH5Qh4ywgiscf0f4BvcAdw?e=fBEzP9) |
| CU-04 | Vídeo técnico — Nodo central | | | | | [Ver vídeo](URL_CENTRAL_TECNICO) |
| CU-05 | Vídeo comercial — Nodo caídas | Consulta del estado del nodo y ocurrencia/simulación de una caída. | ThingsBoard actualiza la telemetría reflejando la caída y Telegram envía el aviso correspondiente. | 00:00–00:35 | Sí: aspecto físico del nodo, ubicación de conexión, telemetría actual y cambio en ThingsBoard al detectar una caída, y aviso en Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQDfjhmgRFHwRJkENG2NQOcHATywn19PtJgl5VNJTBJapQQ?e=zapQWn) |
| CU-06 | Vídeo técnico — Nodo caídas | | | | | [Ver vídeo](URL_CAIDAS_TECNICO) |
| CU-07 | Vídeo comercial — Nodo inundación | Consulta del estado del nodo y detección de una inundación. | ThingsBoard actualiza la telemetría reflejando la inundación y Telegram envía el aviso correspondiente. | 00:00–00:29 | Sí: aspecto físico del nodo, telemetría actual y cambio en ThingsBoard al detectar una inundación, y aviso en Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQA1NfOVNcbiQZ4onXBe4XIhAY9vjIZcDGibLJpXPmfRVn0?e=uA6oHc) |
| CU-08 | Vídeo técnico — Nodo inundación | | | | | [Ver vídeo](URL_INUNDACION_TECNICO) |
| CU-09 | Vídeo comercial — Nodo puerta | Apertura de la puerta monitorizada (incluyendo un horario en el que el residente no debería salir). | ThingsBoard refleja el estado de puerta abierta y, si ocurre fuera del horario permitido, se envía el aviso a Telegram. | 00:00–00:22 | Sí: aspecto físico del nodo, ubicación de colocación, telemetría actual y cambio en ThingsBoard al detectar la puerta abierta, y aviso en Telegram en horario no permitido. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQCOUb-REInxSJ5JP92xix6jAZcYUMONr-ppxqGKFx_-Kf0?e=6113NF) |
| CU-10 | Vídeo técnico — Nodo puerta | | | | | [Ver vídeo](URL_PUERTA_TECNICO) |
| CU-11 | Vídeo comercial — Nodo voz | Emisión de un comando de voz ante el nodo. | ThingsBoard actualiza la telemetría reflejando la detección del comando y Telegram envía el aviso del comando registrado. | 00:00–00:23 | Sí: aspecto físico del nodo, ubicación de colocación, telemetría actual y cambio en ThingsBoard al detectar el comando de voz, y aviso en Telegram del comando enviado. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQAMz544pzELRrLbndRlDOHAAQG27FUwotvbyK5JmSUuq-w?e=RQhd8r) |
| CU-12 | Vídeo técnico — Nodo voz | | | | | [Ver vídeo](URL_VOZ_TECNICO) |
| CU-13 | Vídeo comercial — Nodo pastillero | Envío remoto de la dispensación (comunicación bidireccional), extracción de la pastilla y confirmación de la recogida. | El pastillero dispensa la toma, actualiza la telemetría en ThingsBoard, registra la confirmación de recogida y envía el aviso por Telegram. | 00:00–00:41 | Sí: aspecto físico y colocación del pastillero, proceso de coger una pastilla, comunicación bidireccional de dispensación, telemetría en ThingsBoard, confirmación de recogida y aviso por Telegram. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQClMmAtYTWNSIoOSP4a7DZZASd9w_6XTJkMZFH2Vox7aDQ?e=kFYSxJ) |
| CU-14 | Vídeo técnico — Nodo pastillero | | | | | [Ver vídeo](URL_PASTILLERO_TECNICO) |
| CU-15 | Vídeo comercial — ThingsBoard | Navegación por las distintas vistas y paneles configurados en la plataforma ThingsBoard. | Visualización centralizada de telemetrías actuales, históricos, conectividad Wi-Fi, baterías, OTAs y comunicación bidireccional. | 00:00–00:33 | Sí: telemetrías actuales, histórico de telemetrías y de eventos (caídas, puerta, inundación y voz), vista de Wi-Fi (red conectada y potencia), vista de batería restante por nodo, vista de OTAs y vista de comunicación bidireccional. | [Ver vídeo](https://upm365.sharepoint.com/:v:/s/SBC26M01/IQA5yW8yUu7-Sa7ehWwr7_0iAW3wxjf3gnz5y9NA5v_7UwE?e=z94QyC) |
| CU-16 | Vídeo técnico — ThingsBoard | | | | | [Ver vídeo](URL_THINGSBOARD_TECNICO) |

## 8. EVIDENCIAS sobre implementación de los retos de la asignatura

| Funcionalidad | ¿Implementado? | Descripción / evidencia |
| :--- | :---: | :--- |
| Sensores | Sí | Pmod HYGRO, iAQ-Core C, LDR, MPU6050, sensor de agua Grove, sensor magnético y Pmod MIC3 |
| Actuadores | Sí | Servomotor y LED en el nodo pastillero (además de pantallas OLED en central y pastillero) |
| Plataforma IoT | | |
| ↳ Paneles de monitorización de datos | | |
| ↳ Alarmas y reglas | | |
| Punto de acceso para configurar Wi-Fi y/u otros parámetros | | Página web en el nodo central para cambio de credenciales (detallar si funciona como AP y resto de parámetros) |
| Telegram unidireccional | | |
| Telegram bidireccional | | |
| Bluetooth | Sí | Introducción y actualización de credenciales en el nodo central (incluyendo nodos dormidos) |
| Actualización remota de firmware (OTA) | | |
| Estrategias de ahorro de consumo | Sí | Nodos con modo dormido / reposo (detallar técnica y tiempos) |

### 8.0. Trazabilidad de los retos en el código fuente

#### 8.0.1. Nodo central (ESP32-WROOM-32)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | | |
| Red / comunicaciones entre nodos | | |
| IoT | | |
| Paneles y reglas | | |
| Access Point | | |
| Telegram uni/bidireccional | | |
| OTA | | |
| Bajo consumo | | |

#### 8.0.2. Nodo caídas (ESP32-C3 SuperMini)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | | |
| Red / comunicaciones entre nodos | | |
| IoT | | |
| Paneles y reglas | | |
| Access Point | | |
| Telegram uni/bidireccional | | |
| OTA | | |
| Bajo consumo | | |

#### 8.0.3. Nodo inundación (ESP32-WROOM-32)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | | |
| Red / comunicaciones entre nodos | | |
| IoT | | |
| Paneles y reglas | | |
| Access Point | | |
| Telegram uni/bidireccional | | |
| OTA | | |
| Bajo consumo | | |

#### 8.0.4. Nodo puerta (ESP32-C3 SuperMini)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | | |
| Red / comunicaciones entre nodos | | |
| IoT | | |
| Paneles y reglas | | |
| Access Point | | |
| Telegram uni/bidireccional | | |
| OTA | | |
| Bajo consumo | | |

#### 8.0.5. Nodo voz (ESP32-WROOM-32)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | | |
| Red / comunicaciones entre nodos | | |
| IoT | | |
| Paneles y reglas | | |
| Access Point | | |
| Telegram uni/bidireccional | | |
| OTA | | |
| Bajo consumo | | |

#### 8.0.6. Nodo pastillero (ESP32-C3 SuperMini)

| Funcionalidad | Implementación documentada | Evidencia |
| :--- | :--- | :--- |
| Sensores | | |
| Red / comunicaciones entre nodos |[Cliente del buzón de la Central (UDP + HTTP)](Codigos/VWRM-Pastillero/main/mailbox/mailbox.c), [WiFi y AP de respaldo de la Central](Codigos/VWRM-Pastillero/main/wifi/wifi.c) | |
| IoT |[Cliente MQTT, telemetría, atributos y RPC](Codigos/VWRM-Pastillero/main/thingsboard/thingsboard.c), [hora por SNTP](Codigos/VWRM-Pastillero/main/wifi/wifi.c)| |
| Paneles y reglas | | |
| Access Point | | |
| Telegram uni/bidireccional | | |
| OTA |[Cliente OTA con rollback](Codigos/VWRM-Pastillero/main/ota/ota.c), [particiones](Codigos/VWRM-Pastillero/partitions.csv), [certificado](Codigos/VWRM-Pastillero/main/server_certs/ca_cert.pem), [rollback habilitado](Codigos/VWRM-Pastillero/sdkconfig.defaults)| |
| Bajo consumo |[Modem sleep WiFi](Codigos/VWRM-Pastillero/main/wifi/wifi.c), [apagado automático del Bluetooth](Codigos/VWRM-Pastillero/main/ble/ble.c), [servo sin señal en reposo](Codigos/VWRM-Pastillero/main/servo/servo.c) | |

### 8.1. Punto de acceso y configuración

### 8.2. Plataforma IoT: paneles y reglas
![Thingsboard pantalla inicio](docs/img/thingsboard-inicio.png)

![Thingsboard pantalla históricos](docs/img/thingsboard-historicos.png)

![Thingsboard pantalla WiFi](docs/img/thingsboard-wifi.png)

![Thingsboard pantalla OTA](docs/img/thingsboard-ota.png)

![Thingsboard pantalla beterias](docs/img/thingsboard-baterias.png)

![Thingsboard pantalla alarmas](docs/img/thingsboard-alarmas.png)

![Thingsboard pantalla comunicación bidireccional](docs/img/thingsboard-comunicacion-bidireccional.png)

![Thingsboard rule chain alarmas leves](docs/img/reglas-alarmas-leves.png)

![Thingsboard rule chain alarmas graves](docs/img/reglas-alarmas-graves.png)

### 8.3. Telegram
![Telegram menú](docs/img/telegram-menu.jpeg)

![Telegram info](docs/img/telegram-info.jpeg)

### 8.4. Actualización remota del firmware (OTA)

#### 8.4.1. Nodo central (ESP32-WROOM-32)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI (referenciado mediante enlace desde ThingsBoard) |
| URL o repositorio del firmware | https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/central/app-template.bin  |
| Protocolo de descarga |  |
| Actualización automática periódica |  |
| Frecuencia u horario de comprobación |  |
| Actualización automática por evento |  |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | Botón RPC en ThingsBoard y actualización del parámetro `target_version` |
| Control de versiones | Comparación entre la versión actual y `target_version` (actualiza si son distintas) |

**Política de actualización:**

#### 8.4.2. Nodo caídas (ESP32-C3 SuperMini)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI (referenciado mediante enlace desde ThingsBoard) |
| URL o repositorio del firmware | https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/caida/app-template.bin  |
| Protocolo de descarga |  |
| Actualización automática periódica |  |
| Frecuencia u horario de comprobación |  |
| Actualización automática por evento |  |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | Botón RPC en ThingsBoard y actualización del parámetro `target_version` |
| Control de versiones | Comparación entre la versión actual y `target_version` (actualiza si son distintas) |

**Política de actualización:**

#### 8.4.3. Nodo inundación (ESP32-WROOM-32)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI (referenciado mediante enlace desde ThingsBoard) |
| URL o repositorio del firmware | https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/inundacion/app-template.bin |
| Protocolo de descarga |  |
| Actualización automática periódica |  |
| Frecuencia u horario de comprobación |  |
| Actualización automática por evento |  |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | Botón RPC en ThingsBoard y actualización del parámetro `target_version` |
| Control de versiones | Comparación entre la versión actual y `target_version` (actualiza si son distintas) |

**Política de actualización:**

#### 8.4.4. Nodo puerta (ESP32-C3 SuperMini)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI (referenciado mediante enlace desde ThingsBoard) |
| URL o repositorio del firmware | https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/puerta/app-template.bin  |
| Protocolo de descarga |  |
| Actualización automática periódica |  |
| Frecuencia u horario de comprobación |  |
| Actualización automática por evento |  |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | Botón RPC en ThingsBoard y actualización del parámetro `target_version` |
| Control de versiones | Comparación entre la versión actual y `target_version` (actualiza si son distintas) |

**Política de actualización:**

#### 8.4.5. Nodo voz (ESP32-WROOM-32)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI (referenciado mediante enlace desde ThingsBoard) |
| URL o repositorio del firmware | https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/voz/app-template.bin  |
| Protocolo de descarga |  |
| Actualización automática periódica |  |
| Frecuencia u horario de comprobación |  |
| Actualización automática por evento |  |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | Botón RPC en ThingsBoard y actualización del parámetro `target_version` |
| Control de versiones | Comparación entre la versión actual y `target_version` (actualiza si son distintas) |

**Política de actualización:**

#### 8.4.6. Nodo pastillero (ESP32-C3 SuperMini)

| Característica | Implementación |
| :--- | :--- |
| Plataforma de alojamiento del binario | GitLab ETSISI (referenciado mediante enlace desde ThingsBoard) |
| URL o repositorio del firmware | https://gitlab.etsisi.upm.es/bu0045/vital-wroom-ota/-/raw/main/pastillero/app-template.bin  |
| Protocolo de descarga |  |
| Actualización automática periódica |  |
| Frecuencia u horario de comprobación |  |
| Actualización automática por evento |  |
| Actualización manual por el usuario | Sí |
| Mecanismo de activación manual | Botón RPC en ThingsBoard y actualización del parámetro `target_version` |
| Control de versiones | Comparación entre la versión actual y `target_version` (actualiza si son distintas) |

**Política de actualización:**

### 8.5. Política de ahorro energético

#### 8.5.1. Nodo central (ESP32-WROOM-32)

#### 8.5.2. Nodo caídas (ESP32-C3 SuperMini)

#### 8.5.3. Nodo inundación (ESP32-WROOM-32)

#### 8.5.4. Nodo puerta (ESP32-C3 SuperMini)

#### 8.5.5. Nodo voz (ESP32-WROOM-32)

#### 8.5.6. Nodo pastillero (ESP32-C3 SuperMini)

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

## 11. Especificar versiones de software y librerías utilizadas
