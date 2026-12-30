// Reune las licencias de terceros que van dentro del producto en packaging/THIRD-PARTY-NOTICES.txt
import { readFileSync, writeFileSync, readdirSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const J = 'external/JUCE/modules/', N = 'external/NeuralAmpModelerCore/', F = 'ui/node_modules/@fontsource/';
const wv = 'external/webview2/' + readdirSync(join(root, 'external/webview2')).find((d) => d.startsWith('Microsoft.Web.WebView2')) + '/LICENSE.txt';
const items = [
  ['NeuralAmpModelerCore (MIT)', N + 'LICENSE'],
  ['AudioDSPTools (MIT)', N + 'Dependencies/AudioDSPTools/LICENSE'],
  ['Eigen (MPL 2.0; source: https://gitlab.com/libeigen/eigen)', N + 'Dependencies/eigen/COPYING.MPL2'],
  ['Eigen, parts under BSD', N + 'Dependencies/eigen/COPYING.BSD'],
  ['Steinberg VST 3 SDK (MIT)', J + 'juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt'],
  ['CLAP (MIT)', 'external/clap-juce-extensions/clap-libs/clap/LICENSE'],
  ['clap-helpers (MIT)', 'external/clap-juce-extensions/clap-libs/clap-helpers/LICENSE'],
  ['clap-juce-extensions (MIT)', 'external/clap-juce-extensions/LICENSE.md'],
  ['Microsoft WebView2 SDK', wv],
  ['FLAC', J + 'juce_audio_formats/codecs/flac/Flac Licence.txt'],
  ['Ogg Vorbis', J + 'juce_audio_formats/codecs/oggvorbis/Ogg Vorbis Licence.txt'],
  ['libpng', J + 'juce_graphics/image_formats/pnglib/LICENSE'],
  ['jpeglib (this software is based in part on the work of the Independent JPEG Group)', J + 'juce_graphics/image_formats/jpglib/README'],
  ['zlib', J + 'juce_core/zip/zlib/README'],
  ['HarfBuzz', J + 'juce_graphics/fonts/harfbuzz/COPYING'],
  ['SheenBidi (Apache 2.0)', J + 'juce_graphics/unicode/sheenbidi/LICENSE'],
  ['LV2 (ISC)', J + 'juce_audio_processors_headless/format_types/LV2_SDK/lv2/COPYING'],
  ['Archivo font (SIL OFL 1.1)', F + 'archivo/LICENSE'],
  ['Barlow Condensed font (SIL OFL 1.1)', F + 'barlow-condensed/LICENSE'],
  ['Share Tech Mono font (SIL OFL 1.1)', F + 'share-tech-mono/LICENSE'],
];
const mit = `JSON for Modern C++ (MIT)\n\nCopyright (c) 2013-2025 Niels Lohmann <https://nlohmann.me>\n\n` + readFileSync(join(root, N + 'LICENSE'), 'utf8').split(/\r?\n/).slice(4).join('\n').trim();
const line = '='.repeat(78);
const text = ['Heliostat uses the third-party components below. Built with JUCE (https://juce.com), used under the AGPLv3 (see LICENSE.txt). ASIO support uses the Steinberg ASIO SDK, used under the GPLv3 option; see https://www.gnu.org/licenses/gpl-3.0.html.',
  ...items.map(([t, p]) => `${line}\n${t}\n${line}\n\n${readFileSync(join(root, p), 'utf8').trim()}`), `${line}\n${mit}`].join('\n\n') + '\n';
if (!mit.includes('Permission is hereby granted')) throw new Error('texto MIT incompleto');
writeFileSync(join(root, 'packaging/THIRD-PARTY-NOTICES.txt'), '\ufeff' + text.replace(/\r?\n/g, '\r\n'));
console.log(`${items.length + 1} licencias reunidas`);
