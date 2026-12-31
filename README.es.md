# Heliostat

[English](README.md)

Un rack de estudio virtual para Windows. Arma una cadena con 27 efectos que se ven y se manejan como equipos de rack reales. Úsalo como aplicación o como plug-in en tu DAW (VST3 o CLAP). Cada efecto viene también como plug-in suelto.

![Heliostat con su patchbay y un equipo abierto](docs/screenshot-es.png)

## Qué hace

- **27 equipos:** compresores, limitador, ecualizadores, reverb, delay, modulación, modelador de amplis, drive, corrección de afinación, armonizador, reducción de ruido y más.
- **Patchbay:** hasta 16 equipos en una cadena, con la opción de dividirla en dos caminos paralelos (8 equipos por camino) y un mezclador para unirlos.
- **Presets:** 9 cadenas de fábrica y 138 presets de equipo, además de los tuyos.
- **Modelos de ampli:** carga capturas NAM (`.nam`) y respuestas al impulso de gabinetes. No se incluye ninguna.
- **En vivo:** la aplicación admite controladores ASIO, con entrada y salida mono o estéreo.
- **Plug-ins sueltos:** cada uno de los 27 equipos por separado, con el mismo sonido y los mismos presets que en el rack completo.
- **Deshacer y rehacer** cualquier cambio.

La interfaz está en **español e inglés**, también los nombres impresos en los equipos. Empieza en el idioma de tu Windows. Para cambiarlo, haz clic en el nombre Heliostat (o en AJUSTES en un efecto suelto) y elige ESPAÑOL o ENGLISH.

## Instalación

No hay instalador. Descarga `Heliostat-<versión>-Windows.zip` desde la página de Releases, descomprímelo y copia lo que quieras. Necesitas Windows 10 (1809 o posterior) o Windows 11, de 64 bits.

| Archivo | Dónde va |
|---|---|
| `Heliostat.exe` | Donde quieras. Funciona desde cualquier carpeta. |
| Archivos de `VST3` | `C:\Program Files\Common Files\VST3` |
| Archivos de `CLAP` | `C:\Program Files\Common Files\CLAP` |

"Heliostat" es el rack completo; "Heliostat Solstice" y los demás son efectos sueltos. Después, vuelve a buscar plug-ins en tu DAW. Todavía no hay versiones AAX ni AU.

Los archivos aún no están firmados, así que Windows puede avisarte antes de abrir la aplicación. La interfaz necesita [Microsoft Edge WebView2](https://developer.microsoft.com/microsoft-edge/webview2/#download-section), que Windows 11 y casi todos los Windows 10 ya tienen.

**Empieza con el volumen bajo.** Un micrófono cerca de los altavoces puede producir un acople fuerte.

## Compilarlo

Necesitas Visual Studio 2022 con C++, Node 20 o posterior y Git Bash.

```bash
bash scripts/fetch-deps.sh
cd ui && npm ci && cd ..
powershell -ExecutionPolicy Bypass -File packaging/build.ps1
```

Esto compila la aplicación y todos los plug-ins, ejecuta las pruebas y crea los zip en `dist/`. Los detalles están en las [notas de desarrollo](docs/DEVELOPMENT.md) (en inglés).

## Autoría y licencia

Creado y mantenido por **Angel Zuniga**. Preguntas y problemas: contact@thedawnproject.app

Copyright (C) 2026 Angel Zuniga

Heliostat es software libre: puedes redistribuirlo y modificarlo según los términos de la GNU Affero General Public License, versión 3, publicada por la Free Software Foundation. Se ofrece sin ninguna garantía. Consulta [LICENSE](LICENSE) y los [términos de uso](packaging/terms/TERMS-es.txt). Las licencias de los componentes que usa están en [THIRD-PARTY-NOTICES.txt](packaging/THIRD-PARTY-NOTICES.txt).

ASIO y VST son marcas de Steinberg Media Technologies GmbH.
