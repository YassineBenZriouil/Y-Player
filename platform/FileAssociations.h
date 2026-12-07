#pragma once

#include <QString>
#include <QStringList>

namespace yp::platform {

// Per-user file associations (no admin rights), ADR-017 / ADR-021:
// - Windows: HKEY_CURRENT_USER\Software\Classes. Registering adds Y-Player to "Open with" for each
//   extension; Windows 10/11 deliberately do not let programs make themselves the default, so the
//   user confirms that in Settings > Default apps.
// - macOS: Info.plist CFBundleDocumentTypes puts Y-Player in "Open With"; registering makes it the
//   LaunchServices default viewer for each type. macOS has no API to give a default back, so
//   unregistering is a no-op (the user picks another app in Finder > Get Info).
// - Linux: writes a y-player.desktop under $XDG_DATA_HOME/applications and sets it as the default
//   with xdg-mime; unregistering removes those defaults from $XDG_CONFIG_HOME/mimeapps.list.
QStringList associableExtensions();  // without dots, e.g. "mkv"
QStringList registeredExtensions();  // those currently pointing at Y-Player
bool registerExtensions(const QStringList& extensions, const QString& exePath, QString* error = nullptr);
bool unregisterExtensions(const QStringList& extensions, QString* error = nullptr);
// Whether the OS has a "default apps" settings page that openDefaultAppsSettings() can open.
bool hasDefaultAppsSettings();
void openDefaultAppsSettings();  // no-op where hasDefaultAppsSettings() is false

}  // namespace yp::platform
