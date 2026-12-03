Dr. Unslopovich's diagnosis
Verdict: A well-built editor whose buttons forgot to show where the keyboard is, and a welcome screen that spent half the window on an empty list.
Stack: C++17 / Qt 6 Widgets desktop app (Windows, macOS)
Reviewed: welcome screen, editor with photo tray + text decor, layers panel, command palette. Running app (offscreen Qt build on Linux, 1680×1020), dark theme only.
Score before: 19/24 Outpatient  Task path 4 · Truth 4 · Native fit 3 · States 3 · Access 2 · Specificity 3
Score after:  21/24 Discharged  Task path 4 · Truth 4 · Native fit 3 · States 3 · Access 4 · Specificity 3
Performance: Not profiled. Exports already run in the background (toasts say so).

Critical (fixed)
- src/ui/theme.cpp: QToolButton / QPushButton / checkbox / slider / lists had no :focus style, so Tab moved focus invisibly. -> Added focus borders in the accent colour, padding compensated so nothing shifts.
- src/ui/*: 53 icon-only buttons had a tooltip but no accessible name. -> theme.cpp installs an app-wide filter that copies the tooltip into the accessible name when a button has no text (keeps any name set by hand).

Noticeable (fixed)
- src/ui/welcome_screen.cpp: at 1680 px the recent-files column took ~1000 px and its "Mở thiết kế…" button stretched across it, while the design cards were squeezed. -> Both columns capped (780 / 380 px) and centred; cards widen to fill their row.

Minor (fixed)
- src/ui/main_window.cpp:191: editor tips ("Nhấp đúp ảnh để cắt…") showed in the status bar on the welcome screen. -> Shown only while the editor is open.

Minor (not changed)
- Section labels in tracked small caps (TẠO THIẾT KẾ MỚI, GẦN ĐÂY, VỊ TRÍ & KÍCH THƯỚC) are a common generated-look habit; kept because they match the brand tagline and the rest of the panel system.
- Floating text bar sits over the photo above the selected text; fine for now, watch for complaints when the text is near the top.

Worth keeping
- Undo/redo everywhere, background export with clear success/error toasts that name the file and the cause.
- Neutral greys for judging photo colour, one warm accent, real studio vocabulary (Khay ảnh, Lưu & ảnh tiếp, Đồng bộ) and Korean/Chinese/English decor content: it looks like this studio's tool, not a template.
- Disabled "Đồng bộ" explains itself in its tooltip.

Not checked
- Detector: does not read C++ (filesScanned 0).
- Real Windows/macOS rendering, high-DPI, 200% text scaling, screen readers (NVDA / VoiceOver).
- Light theme (the app has only a dark theme, by design for photo work).
- Performance with hundreds of photos in the tray.
- Qt's own clear button inside search fields has no accessible name (Qt internal).
