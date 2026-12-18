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

A nivel operativo, **en situación normal todos los nodos trabajan de forma independiente**. La **arquitectura maestro-esclavo** únicamente entra en acción en dos escenarios concretos:

1. **Envío y actualización de credenciales:** si algún nodo se encuentra dormido, las nuevas credenciales se introducen a través del **Bluetooth** o de la **página web del nodo central**. Cuando ese nodo despierta, pregunta al nodo central si existe algún cambio de credenciales para ponerse al día.
2. **Caída de Wi-Fi o de electricidad:** durante el tiempo que se haya perdido el servicio, el **nodo central** recibe todos los avisos ocurridos. En esa situación puede ejecutar funciones propias o **pedir a otros nodos que realicen funciones excepcionales** que en condiciones normales no llevarían a cabo —por ejemplo, hacer que **parpadee la luz del pastillero** o **cambiar el contenido de la pantalla OLED del pastillero** en caso de emergencia—.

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
