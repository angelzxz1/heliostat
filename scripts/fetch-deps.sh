#!/usr/bin/env bash
# Descarga las dependencias fijadas en external/ (JUCE, NeuralAmpModelerCore, CLAP y, en Windows, el SDK de WebView2).
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p external

JUCE_TAG=8.0.15
NAM_COMMIT=98e6836298529c130241c3a54fc990a2c841f3ec   # NeuralAmpModelerCore v0.7.0
WEBVIEW2_VERSION=1.0.2903.40
CLAP_COMMIT=b37119e4ddf7da3cc386370ae51831c6b37c0333   # clap-juce-extensions (main; los tags antiguos no admiten JUCE 8.0.15)

if [ ! -d external/JUCE ]; then
  git clone --depth 1 --branch "$JUCE_TAG" https://github.com/juce-framework/JUCE.git external/JUCE
fi

if [ ! -d external/NeuralAmpModelerCore ]; then
  git clone https://github.com/sdatkinson/NeuralAmpModelerCore.git external/NeuralAmpModelerCore
  git -C external/NeuralAmpModelerCore checkout "$NAM_COMMIT"
  git -C external/NeuralAmpModelerCore submodule update --init --recursive --depth 1
fi

if [ ! -d external/clap-juce-extensions ]; then
  git clone https://github.com/free-audio/clap-juce-extensions.git external/clap-juce-extensions
  git -C external/clap-juce-extensions checkout "$CLAP_COMMIT"
  git -C external/clap-juce-extensions submodule update --init --recursive --depth 1
fi

case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*|Windows_NT)
    dir="external/webview2/Microsoft.Web.WebView2.$WEBVIEW2_VERSION"
    if [ ! -d "$dir" ]; then
      # el tar de Windows abre archivos zip; Git Bash no siempre trae unzip (en GitHub Actions no esta)
      rm -rf external/webview2/tmp
      mkdir -p external/webview2/tmp
      curl -fsSL -o external/webview2/webview2.zip "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/$WEBVIEW2_VERSION"
      "$(cygpath -u "$SYSTEMROOT")/System32/tar.exe" -xf external/webview2/webview2.zip -C external/webview2/tmp
      mv external/webview2/tmp "$dir"
      rm external/webview2/webview2.zip
    fi
    ;;
esac
echo "dependencias listas"
