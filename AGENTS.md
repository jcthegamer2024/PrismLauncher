# Repository guidance

This checkout contains a custom Prism Launcher redesign on `ui/modern-redesign`. Work in the existing C++23 and Qt 6 Widgets presentation layer. Keep changes focused so upstream updates remain easy to merge. Follow the formatting conventions in [.clang-format](.clang-format) and read [CONTRIBUTING.md](CONTRIBUTING.md) before any upstream-facing work. Prism upstream typically closes AI-assisted contributions.

## Glass redesign

The Glass application theme uses a charcoal base, a purple accent, restrained gradients, compact navigation, and the existing landscape artwork. Modrinth informed layout and density. Keep the visual identity recognizably Prism and preserve the native window controls, keyboard shortcuts, accessible control names, and other application themes.

- **Theme and assets.** [GlassTheme.cpp](launcher/ui/glass/GlassTheme.cpp) provides the palette, scoped style hooks, and SVG lookup. Shared styles and resources live in [glass.qss](launcher/resources/glass/glass.qss) and [glass.qrc](launcher/resources/glass/glass.qrc). Prefer shared styles for repeated controls and scoped selectors for specialized widgets. Reuse existing SVGs, artwork, and meaningful Minecraft icons.
- **Instance library.** [LibraryShell](launcher/ui/glass/LibraryShell.cpp) owns the navigation rail, search, view mode, contextual panel, and unified footer. [MainWindow](launcher/ui/MainWindow.cpp) supplies the existing actions and status labels and restores the classic layout when switching themes. [InstanceView](launcher/ui/instanceview/InstanceView.cpp) still owns grouping, selection, keyboard navigation, and drag and drop. [InstanceCards](launcher/ui/glass/InstanceCards.cpp) paints the cards and shares hit areas with the shell. Keep grid measurements, card proportions, and painted action hit areas aligned. Keep metadata reads side-effect-free so rendering cards does not load instance profiles.
- **Instance editor.** [InstanceWindow](launcher/ui/InstanceWindow.cpp) remains a separate native window because [Application](launcher/Application.cpp) tracks it per instance and uses it as a dialog parent for the launch controller. Its Glass header and segmented navigation reuse [InstancePageProvider](launcher/InstancePageProvider.h) and [PageContainer](launcher/ui/widgets/PageContainer.cpp). Preserve page IDs, conditional visibility, selection, and the existing open, close, and apply lifecycle. Mods and Minecraft Log still open through their original page IDs. Confirm settings saves, active instance ownership, running-state transitions, and console updates before changing how editor pages are hosted.
- **Resource management.** [ExternalResourcesPage](launcher/ui/pages/instance/ExternalResourcesPage.cpp) supplies the toolbar, search, empty state, and table presentation shared by Mods, resource packs, texture packs, shaders, and data packs. It keeps the resource model, proxy, delegate metadata, and existing `QAction` objects. The Glass switch uses Qt’s check-state path. Keep its painted and interactive bounds aligned and retain sorting, column preferences, multiselection, file drops, and secondary actions. Use only metadata the model supplies.
- **Secondary surfaces.** [WideBar](launcher/ui/widgets/WideBar.cpp) supplies the compact action layout for Version, Worlds, Servers, and Screenshots. The log pages keep their existing widgets with search above the output. Launcher settings, accounts, creation, discovery, Java, and progress or confirmation dialogs inherit shared controls where applicable. Individual dialog layouts and icon treatments remain open work.

## Build and verification

Use the existing configured build directory when available. For a single-config build with tests enabled, the following commands rebuild the launcher and test target. Substitute the actual build directory and add `--config <configuration>` to the build and `-C <configuration>` to CTest for multi-config builds.

```sh
cmake --build build --target PrismLauncher LauncherTests
ctest --test-dir build --output-on-failure
```

For presentation changes, run the launcher with `--dir <temporary-fixture-directory>` and select Glass. Use a disposable fixture for file operations and settings changes. Check populated and empty libraries, narrow and wide windows, list and card views, selection and group collapse, and switching between Glass and another theme. Check empty and populated Mods pages, search and clear, both mouse and keyboard interaction, enable and disable, bulk selection, and access to secondary actions. For editor changes, open pages from the library and via page IDs, and verify title metadata and close behavior. Exercise a live instance when changing launch or console lifecycle.

Phase 3 passed a macOS build, all 23 CTest cases, and rendered fixture smoke checks. Windows, Linux, and live Minecraft launch were outside that test run. The macOS build kit and smoke harness used temporary local paths, so future builds should use their own configured dependencies and fixtures.
