# KBQuick Third-Party Notices

This document summarizes the third-party components used or bundled by KBQuick (v0.14.0) and their license information. The complete license texts are available in the
`LICENSES/` directory. KBQuick itself is released under **GPL-3.0-only** (see the `LICENSE` file in the root directory); the licenses/copyrights of the third-party components belong to their respective owners.

---

## 1. Libraries Compiled and Linked

| Component | Version | License | Copyright / Author | Homepage | Notes |
|-----------|---------|---------|--------------------|----------|-------|
| QScintilla | 2.14.1 | GPL-3.0 | Riverbank Computing | <https://www.riverbankcomputing.com/software/qscintilla/> | Statically linked; the bundled Scintilla engine is under an MIT-style license |
| Scintilla | Bundled with QScintilla 2.14.1 | MIT-style (License for Scintilla and SciTE) | Neil Hodgson et al. | <https://www.scintilla.org/> | Embedded engine of QScintilla; not modified separately |
| cmark-gfm | 0.29.0.gfm.13 | BSD-2-Clause | John MacFarlane and GitHub contributors | <https://github.com/github/cmark-gfm> | Statically linked; Markdown parsing |
| spdlog | 1.17.0 | MIT | Gabi Melman | <https://github.com/gabime/spdlog> | Statically linked; linked when logging is enabled (enabled by default) |
| fmt | 12.1.0 | MIT | Victor Zverovich et al. | <https://github.com/fmtlib/fmt> | Statically linked; dependency of spdlog |

## 2. Qt Runtime (Dynamically Linked)

| Component | Version | License | Notes |
|-----------|---------|---------|-------|
| Qt | 6.8.3 | LGPL-3.0 (also available under GPL-3.0 or a commercial license) | Distributed as dynamically linked DLLs: `Qt6Core/Qt6Gui/Qt6Network/Qt6Svg/Qt6Widgets` and platform/image plugins; users may replace the corresponding DLLs. License text: `LICENSES/qt-lgpl-3.0.txt` |

## 3. Frontend Resources (Distributed with the `runtime/` Directory)

| Component | Version | License | Copyright / Author | Homepage | Notes |
|-----------|---------|---------|--------------------|----------|-------|
| github-markdown-css | 5.9.0 | MIT | Sindre Sorhus | <https://github.com/sindresorhus/github-markdown-css> | runtime/css |
| highlight.js | 11.11.1 | BSD-3-Clause | Ivan Sagalaev, Josh Goebel and contributors | <https://highlightjs.org/> | runtime/js, runtime/css |
| normalize.css | master | MIT | Nicolas Gallagher and Jonathan Neal | <https://github.com/necolas/normalize.css> | runtime/css |
| KaTeX | 0.16.47 | MIT (code and fonts) | Khan Academy and contributors | <https://katex.org/> | runtime/katex (including fonts) |
| Prism.js | 1.30.0 | MIT | Lea Verou and contributors | <https://prismjs.com/> | runtime/prism |
| Mermaid | 10.9.6 | MIT | Knut Sveidqvist and contributors | <https://mermaid.js.org/> | runtime/mermaid (`mermaid.min.js`, UMD/IIFE build); enabled. The UMD build is used because the preview opens via `file://` in the system browser, where ES modules would be blocked by CORS |

## 4. Components Retained in the Repository but Unused

The following directories are kept in `third_party/`; they are not part of the build or runtime. Their licenses are archived for distribution along with the repository:

| Component | Version | License | Copyright / Author |
|-----------|---------|---------|--------------------|
| cmark | 0.31.2 | BSD-2-Clause | John MacFarlane |
| nlohmann/json | 3.12.0 | MIT | Niels Lohmann |
| utfcpp | 4.1.0 | BSL-1.0 | Nemanja Trifunovic |

## 5. License Text Index (`LICENSES/` Directory)

| File | Corresponding Component |
|------|-------------------------|
| `QScintilla-GPL-3.0.txt` | QScintilla (full GPL-3.0 text) |
| `Scintilla-MIT.txt` | Scintilla engine |
| `cmark-gfm-BSD-2-Clause.txt` | cmark-gfm |
| `spdlog-MIT.txt` | spdlog |
| `fmt-MIT.txt` | fmt |
| `qt-lgpl-3.0.txt` | Qt (full LGPL-3.0 text) |
| `github-markdown-css-MIT.txt` | github-markdown-css |
| `highlightjs-BSD-3-Clause.txt` | highlight.js |
| `normalize.css-MIT.txt` | normalize.css |
| `katex-MIT.txt` | KaTeX (code) |
| `katex-fonts-MIT.txt` | KaTeX (fonts) |
| `prismjs-MIT.txt` | Prism.js |
| `mermaid-MIT.txt` | Mermaid |
| `cmark-0.31.2-BSD-2-Clause.txt` | cmark (unused) |
| `nlohmann_json-MIT.txt` | nlohmann/json (unused) |
| `utfcpp-BSL-1.0.txt` | utfcpp (unused) |
