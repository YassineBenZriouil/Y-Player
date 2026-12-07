#include "platform/FileAssociations.h"

#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

namespace yp::platform {
namespace {

// The running app's bundle id; empty when not running from Y-Player.app (tests, bare binaries).
NSString* bundleId() {
    NSString* id = [NSBundle mainBundle].bundleIdentifier;
    return id.length > 0 ? id : nil;
}

// Uniform Type Identifier LaunchServices uses for a file extension (nil if macOS has none).
// Returned as a strong NSString so it outlives the UTType it came from.
NSString* contentType(const QString& ext) {
    UTType* type = [UTType typeWithFilenameExtension:ext.toNSString()];
    return type == nil ? nil : [type.identifier copy];
}

// LSCopy/LSSetDefaultRoleHandlerForContentType are deprecated since macOS 12 but are still the only
// synchronous API; the NSWorkspace replacement reports completion asynchronously.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
bool isDefaultFor(const QString& ext, NSString* bundle) {
    NSString* uti = contentType(ext);
    if (uti == nil) return false;
    const CFStringRef handler = LSCopyDefaultRoleHandlerForContentType((__bridge CFStringRef)uti, kLSRolesViewer);
    if (handler == nullptr) return false;
    const bool ours = [(__bridge NSString*)handler caseInsensitiveCompare:bundle] == NSOrderedSame;
    CFRelease(handler);
    return ours;
}

bool makeDefaultFor(const QString& ext, NSString* bundle) {
    NSString* uti = contentType(ext);
    return uti != nil && LSSetDefaultRoleHandlerForContentType((__bridge CFStringRef)uti, kLSRolesViewer,
                                                               (__bridge CFStringRef)bundle) == noErr;
}
#pragma clang diagnostic pop

}  // namespace

QStringList registeredExtensions() {
    QStringList found;
    @autoreleasepool {
        NSString* bundle = bundleId();
        if (bundle == nil) return found;
        for (const QString& ext : associableExtensions()) {
            if (isDefaultFor(ext, bundle)) found << ext;
        }
    }
    return found;
}

bool registerExtensions(const QStringList& extensions, const QString& exePath, QString* error) {
    Q_UNUSED(exePath);  // LaunchServices identifies the app by bundle id, not by path
    @autoreleasepool {
        NSString* bundle = bundleId();
        if (bundle == nil) {
            if (error) *error = QStringLiteral("Y-Player is not running from its app bundle");
            return false;
        }
        QStringList failed;
        for (const QString& ext : extensions) {
            if (!associableExtensions().contains(ext)) continue;  // only the formats we actually play
            if (!makeDefaultFor(ext, bundle)) failed << ext;
        }
        if (!failed.isEmpty()) {
            if (error) *error = QStringLiteral("macOS refused: %1").arg(failed.join(QStringLiteral(", ")));
            return false;
        }
    }
    return true;
}

bool unregisterExtensions(const QStringList& extensions, QString* error) {
    // LaunchServices cannot hand a type back to "no default"; the user picks another app instead.
    Q_UNUSED(extensions);
    Q_UNUSED(error);
    return true;
}

bool hasDefaultAppsSettings() { return false; }

void openDefaultAppsSettings() {}

}  // namespace yp::platform
