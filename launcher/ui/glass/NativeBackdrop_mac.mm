// SPDX-License-Identifier: GPL-3.0-only
#include "NativeBackdrop.h"

#include <QApplication>
#include <QWidget>
#include <AppKit/AppKit.h>

#include "GlassTheme.h"

@interface PrismBackdropView : NSVisualEffectView
@end

@implementation PrismBackdropView
- (NSView*)hitTest:(NSPoint)point
{
    return nil;
}
@end

namespace {
PrismBackdropView* backdropFor(NSView* content)
{
    for (NSView* view in content.superview.subviews) {
        if ([view isKindOfClass:PrismBackdropView.class])
            return (PrismBackdropView*)view;
    }
    return nil;
}
}

bool Glass::hasMacBackdrop(WId viewId)
{
    return backdropFor((NSView*)viewId) != nil;
}

bool Glass::setMacBackdrop(QWidget* widget, bool enabled)
{
    NSView* content = (NSView*)widget->internalWinId();
    NSWindow* window = content.window;
    if (!window || !content.superview || !(window.styleMask & NSWindowStyleMaskTitled))
        return false;

    auto* backdrop = backdropFor(content);
    if (!enabled || NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency) {
        if (backdrop) {
            [backdrop removeFromSuperview];
            const auto color = QApplication::palette().window().color();
            window.backgroundColor = [NSColor colorWithRed:color.redF() green:color.greenF() blue:color.blueF() alpha:1];
        }
        return false;
    }

    if (!backdrop) {
        backdrop = [[PrismBackdropView alloc] initWithFrame:content.frame];
        backdrop.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        backdrop.blendingMode = NSVisualEffectBlendingModeBehindWindow;
        backdrop.state = NSVisualEffectStateFollowsWindowActiveState;
        [backdrop setAccessibilityElement:NO];
        [content.superview addSubview:backdrop positioned:NSWindowBelow relativeTo:content];
#if !__has_feature(objc_arc)
        [backdrop release];
#endif
    }

    backdrop.material = NSVisualEffectMaterialSidebar;
    backdrop.appearance = [NSAppearance appearanceNamed:isLight() ? NSAppearanceNameAqua : NSAppearanceNameDarkAqua];
    window.opaque = NO;
    window.backgroundColor = NSColor.clearColor;
    return true;
}
