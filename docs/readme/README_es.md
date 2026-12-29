<div align="center">

<img src="../icon.png" alt="Ícono de Gangstar: West Coast Hustle" width="120" height="120">

# Gangstar: West Coast Hustle para PC

**Juega este clásico en Windows con teclado y mouse.**

[![Versión para PC](https://img.shields.io/badge/release-v2.0.0-4de7ca?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases/latest)
[![Plataforma – Windows x64](https://img.shields.io/badge/platform-Windows%20x64-8cc8eb?style=for-the-badge&labelColor=313f53)](#requirements)
[![Licencia – MIT](https://img.shields.io/badge/license-MIT-fa99eb?style=for-the-badge&labelColor=313f53)](https://github.com/BossKnew/Gangstar-WCH-PC-Port/blob/main/LICENSE)

[English](../../README.md) | [Deutsch](README_de.md) | **[Español](README_es.md)** | [Français](README_fr.md) | [日本語](README_ja.md) | [한국어](README_ko.md) | [Português](README_pt.md) | [Русский](README_ru.md) | [简体中文](README_zh-Hans.md) | [繁體中文](README_zh-Hant.md)

<img src="../gwch-04.webp" alt="Menú principal" width="49%"> <img src="../gwch-03.webp" alt="Personaje junto a un auto en la playa, con el muelle y la rueda de la fortuna al fondo" width="49%">

</div>

> [!NOTE]
> **Un agradecimiento especial** a [@jessicanataliagta](https://github.com/jessicanataliagta) y a quienes colaboraron en [AndroidRecomp](https://github.com/jessicanataliagta/AndroidRecomp). Su trabajo fue una referencia muy útil para adaptar el juego a PC.

## ✨ Características principales

- Juega a resoluciones de hasta **4K a 60 FPS** y ajusta la distancia de dibujado, la densidad del tráfico y la cantidad de peatones.
- En **Opciones → Avanzado** puedes activar por separado las sombras mejoradas, la iluminación global y los reflejos mejorados.
- En equipos compatibles, elige **XeSS** para el reescalado.
- La versión portátil incluye las bibliotecas gráficas. Puedes jugar sin instalar herramientas de desarrollo.

<a name="requirements"></a>

## 💻 Requisitos del sistema

- Windows 10 u 11 (x64) y una GPU compatible con Direct3D 12.
- Tu propia copia autorizada de **Gangstar: West Coast Hustle HD 3.1.2** para Android. El ZIP no incluye el APK original ni el paquete de datos.

## 📦 Instalación

1. Descarga el ZIP para Windows x64 desde [Releases](https://github.com/BossKnew/Gangstar-WCH-PC-Port/releases) y descomprímelo en una carpeta en la que tengas permiso de escritura. Deja `libxess.dll` en la misma carpeta que `GangstarWCH.exe`.
2. Coloca un solo APK sin modificar en `GameFiles`. El nombre del archivo no importa.
3. Descomprime el paquete de datos de la versión 3.1.2 en `GameFiles\Data` o en cualquier subcarpeta. El juego encuentra los archivos automáticamente, así que puedes conservar la estructura original, por ejemplo, `GameFiles\Data\gameloft\games\gangstar`.
4. Ejecuta `GangstarWCH.exe`. Deja el APK y los archivos descomprimidos en su lugar. El juego los necesita cada vez que lo inicias.

<details>
<summary>Verificar los archivos del juego</summary>

En la carpeta del juego, ejecuta `.\GangstarWCH.exe --verify-files` para verificar el APK y guardar en caché los archivos de los menús y de los idiomas sin iniciar el juego.

**SHA-256 del APK compatible** `163054b339abdb685ce43c2f71cf5b6c6a4898fa7bb40761f595b3bd4e55fa78`

</details>

## 🌐 Idiomas

Si **compilas el juego desde el código fuente** con las opciones predeterminadas, podrás jugar en los siete idiomas originales del juego (inglés, francés, alemán, español, italiano, japonés y portugués de Brasil).

El **ZIP para Windows de la sección Releases** también incluye chino simplificado (简体中文), chino tradicional (繁體中文), coreano (한국어), ruso (Русский) y turco (Türkçe), lo que suma 12 idiomas. El juego conserva tu elección al actualizarse.

En **Options → General**, elige el idioma y haz clic en **OK**.

## 💾 Partidas guardadas y configuración

Antes de actualizar, haz una copia de seguridad de la carpeta `userdata`, ubicada junto al ejecutable.

| Archivo | Contenido |
| --- | --- |
| `Gangstar2.sav` | Progreso guardado en los puntos de control |
| `Gangstar2.preferences` | Idioma y preferencias del juego |
| `pc-settings.ini` | Configuración de pantalla y gráficos |

Las capturas de pantalla y los registros (`run.log`, `run.csv`) se guardan en la carpeta del juego. El juego puede volver a crear la carpeta `cache`.

## 🎮 Controles

| Acción | Control |
| --- | --- |
| Moverte o conducir | WASD o las teclas de dirección |
| Mover la cámara / apuntar | Mueve el mouse / mantén presionado el botón derecho |
| Atacar | Botón izquierdo del mouse o barra espaciadora |
| Cambiar de arma | Gira la rueda del mouse cuando no uses la mira telescópica |
| Ajustar el zoom de la mira | Rueda del mouse |
| Subir a un vehículo o bajar de él | F |
| Entrar a una tienda | Acércate a pie al marcador amarillo y presiona E |
| Usar el minimapa o la radio | Mantén presionada la tecla Alt y haz clic o arrastra el cursor |
| Abrir el mapa / omitir / confirmar | Tab / Retroceso / Enter |
| Alternar pantalla completa sin bordes / guardar una captura BMP | F11 / F12 |

Mantén presionado el botón derecho del mouse para apuntar. Suéltalo para liberar la mira. La asistencia de apuntado da prioridad a los objetivos cercanos que estén a la vista en el centro de la pantalla.

Cuando vas a pie y atacas con el botón izquierdo o la barra espaciadora, la mira puede fijarse automáticamente en un enemigo cercano. Seguirá fija aunque dejes de atacar o muevas el mouse. Para liberarla, presiona y suelta el botón derecho.

Para salir, cierra la ventana.

## 🖥️ Pantalla y gráficos

| Menú | Opciones (valores predeterminados en negrita) |
| --- | --- |
| Pantalla | 720p, 1080p, **1440p**, 2160p · 30 o **60 FPS** · **Modo ventana** · **VSync desactivado** |
| Gráficos | **SMAA alto** · **Filtrado anisotrópico 16×** · **Distancia de dibujado 6×** · **Densidad de vehículos y peatones 2×** |
| Avanzado | XeSS **Desactivado** / Calidad (1,5×) / Equilibrado (1,7×) / Rendimiento (2×) · Los tres efectos **desactivados** |

Al activar el reescalado, se bloquea el ajuste de suavizado de bordes y la interfaz conserva la resolución de salida.

Los tres efectos funcionan tanto a resolución nativa como con XeSS.

- **Iluminación global (SSGI)** — Simula cómo rebota la luz entre superficies cercanas. Una pared iluminada puede teñir la acera. El tono se desvanece cuando la pared sale de la pantalla. Con las sombras mejoradas, las superficies en sombra reflejan menos luz y se aprecia más la luz fría del cielo en esas zonas.
- **Sombras mejoradas** combina las sombras dinámicas de edificios, árboles, personajes y vehículos con sombras de contacto (GTAO) en pies, neumáticos y esquinas. Si ya tenías activada la oclusión ambiental, ahora se aplican ambos efectos y puede aumentar la carga de la GPU.
- **Reflejos mejorados** — Los reflejos del entorno en la carrocería y los cristales cambian según el ángulo de la cámara. El agua cercana refleja los objetos visibles en pantalla y las ondas distorsionan su reflejo.

<details>
<summary>Opciones de inicio para una sola sesión</summary>

`--fps 30`, `--draw-distance 1` a `12`, `--traffic 1` a `4`, `--pedestrians 1` a `4`, `--haze off|light|medium|strong`, `--af off|2|4|8|16`, `--no-smaa`, `--skip-intro`, `--mute`, `--trace`.

</details>

## 🛠️ Compilar desde el código fuente

Necesitas las herramientas de compilación de Visual Studio para x64 compatibles con C++20, un SDK de Windows con `fxc.exe` y `rc.exe`, y Python 3.10 o posterior (probado con 3.12). Prepara `GameFiles` en la raíz del repositorio siguiendo los pasos de instalación. Luego ejecuta estos comandos en PowerShell.

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\Build.ps1
.\bin\GangstarWCH.exe
```

<details>
<summary>SDK de XeSS y opciones de compilación</summary>

De forma predeterminada, el juego se renderiza a resolución nativa. Para habilitar el reescalado, coloca el SDK oficial de Intel XeSS con sus avisos de licencia en la siguiente carpeta y ejecuta `.\Build.ps1 -SdkRoot .\sdk`.

```text
sdk/
  XeSS-SDK-3.0.2/
```

- `-Python` permite elegir el intérprete.
- Usa `-HostOnly` si solo cambiaste el componente de Windows en C++ desde la última compilación completa. Si modificaste el traductor, recompila todo el proyecto.
- `-RebuildLanguages` usa las hojas de cálculo privadas con las traducciones de `localization/` (`strings`, `strings-TW`, `strings-KO`, `strings-RU`, `strings-TR`) y las fuentes `SourceHanSans.ttc` y `Rubik-VariableFont_wght.ttf` de la carpeta `Fonts/` en la raíz de los SDK. Usa `-RebuildChinese` para regenerar solo las dos variantes de chino.
- `-Release` requiere el SDK de XeSS y los cinco paquetes de idioma locales. Valida los paquetes y genera el ZIP con 12 idiomas en `Release`.
- Para probar el traductor, instala `unicorn==2.1.4` en el entorno virtual y ejecuta `.\.venv\Scripts\python.exe tools\check_lift.py`. La prueba compara los resultados de ejecutar el código ARM y Thumb original con los de ejecutar su versión traducida a x64.

También puedes usar `../GangstarWCH-Android` si ahí tienes el APK y la carpeta de datos `Gangstar-West-Coast-Hustle-HD-3.1.2-OBB`.

</details>

## 🧩 Compatibilidad

Durante la compilación, el traductor convierte a x64 las instrucciones ARM y Thumb de la biblioteca del juego para Android (versión 3.1.2). La aplicación de Windows usa Direct3D 12, XAudio2 y Media Foundation. La tienda de Android, los pagos, la telemetría y los servicios web están desactivados. Las pruebas aún no abarcan toda la historia ni todas las configuraciones de GPU.

## ⚖️ Licencia

**La [licencia MIT](../../LICENSE) solo cubre el código de la capa de compatibilidad desarrollado por este proyecto**. Esto incluye el componente de Windows, el traductor de código y los adaptadores de plataforma.

La licencia no otorga derechos sobre el APK, el paquete de datos, el código original o traducido del juego, el ícono, las ilustraciones, las fuentes ni los textos localizados. Los [componentes de terceros](../../THIRD_PARTY_NOTICES.md) conservan sus propias licencias. El ZIP incluye `LICENSE` y la carpeta `licenses/`.

Este proyecto no oficial es independiente de Gameloft.
