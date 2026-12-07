add_library(yp_ui STATIC
  DiagnosticsDialog.cpp DiagnosticsDialog.h
  Icons.cpp Icons.h
  MainWindow.cpp MainWindowMenus.cpp MainWindow.h
  PlaylistModel.cpp PlaylistModel.h
  PlaylistPanel.cpp PlaylistPanel.h
  SeekSlider.cpp SeekSlider.h
  SettingsDialog.cpp SettingsDialog.h
  ShortcutDialog.cpp ShortcutDialog.h
  ShortcutMap.cpp ShortcutMap.h
  SubtitleStyleDialog.cpp SubtitleStyleDialog.h
  Theme.cpp Theme.h YbzTokens.h
  VideoWidget.cpp VideoWidget.h
  WelcomeView.cpp WelcomeView.h)
target_link_libraries(yp_ui PUBLIC Qt6::Widgets yp_core PRIVATE yp_platform)
yp_target_defaults(yp_ui)

# Control icons (ADR-024): outline SVGs on the YBZ 24 px grid, parsed and tinted at runtime by
# Icons.cpp (no QtSvg dependency). The target form links the resource object into every consumer
# of the static library, so no Q_INIT_RESOURCE is needed.
qt_add_resources(yp_ui "yp_ui_icons"
  PREFIX "/yp/icons"
  BASE icons
  FILES
    icons/add.svg
    icons/close.svg
    icons/exit-fullscreen.svg
    icons/fullscreen.svg
    icons/mute.svg
    icons/next.svg
    icons/open.svg
    icons/pause.svg
    icons/play.svg
    icons/playlist.svg
    icons/previous.svg
    icons/remove.svg
    icons/settings.svg
    icons/stop.svg
    icons/subtitles.svg
    icons/trash.svg
    icons/volume.svg)
