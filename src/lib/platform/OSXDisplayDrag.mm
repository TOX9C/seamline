/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/OSXDisplayDrag.h"

#include "deskflow/OptionTypes.h"

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include <algorithm>

namespace deskflow {
namespace {

// NSScreen uses bottom-left coordinates. Match the Quartz rectangles the
// client reported instead of assuming NSScreen lists displays left to right.
NSScreen *screenFor(DisplayRect display)
{
  for (NSScreen *screen in NSScreen.screens) {
    const auto id = [screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
    if (CGRectEqualToRect(CGDisplayBounds(id), CGRectMake(display.x, display.y, display.w, display.h))) {
      return screen;
    }
  }
  return nil;
}

NSPanel *makeHint(NSString *name, bool right)
{
  auto *title = [NSTextField labelWithString:name];
  title.font = [NSFont systemFontOfSize:14 weight:NSFontWeightSemibold];
  title.textColor = NSColor.whiteColor;
  title.lineBreakMode = NSLineBreakByTruncatingTail;
  [title sizeToFit];
  const CGFloat width = std::clamp(NSWidth(title.frame) + 70, 172., 300.);
  const NSRect frame = NSMakeRect(0, 0, width, 62);
  NSPanel *panel =
      [[NSPanel alloc] initWithContentRect:frame
                                 styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                                   backing:NSBackingStoreBuffered
                                     defer:NO];
  panel.opaque = NO;
  panel.backgroundColor = NSColor.clearColor;
  panel.hasShadow = YES;
  panel.ignoresMouseEvents = YES;
  panel.hidesOnDeactivate = NO;
  panel.level = NSPopUpMenuWindowLevel;
  panel.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
  panel.animationBehavior = NSWindowAnimationBehaviorNone;

  NSView *card = panel.contentView;
  card.wantsLayer = YES;
  card.layer.cornerRadius = 14;
  card.layer.masksToBounds = YES;
  card.layer.backgroundColor = [NSColor colorWithSRGBRed:0.09 green:0.12 blue:0.11 alpha:0.96].CGColor;
  card.layer.borderColor = [NSColor colorWithWhite:1 alpha:0.18].CGColor;
  card.layer.borderWidth = 1;

  const CGFloat textX = right ? 14 : 50;
  auto *caption = [NSTextField labelWithString:@"Hold to move to"];
  caption.font = [NSFont systemFontOfSize:12];
  caption.textColor = [NSColor colorWithWhite:1 alpha:0.75];
  caption.frame = NSMakeRect(textX, 34, width - 62, 17);
  title.frame = NSMakeRect(textX, 12, width - 62, 20);
  [card addSubview:caption];
  [card addSubview:title];

  NSColor *accent = [NSColor colorWithSRGBRed:0.45 green:0.88 blue:0.73 alpha:1];
  NSString *symbol = right ? @"arrow.right" : @"arrow.left";
  auto *arrow = [NSImageView imageViewWithImage:[NSImage imageWithSystemSymbolName:symbol
                                                          accessibilityDescription:nil]];
  arrow.symbolConfiguration = [NSImageSymbolConfiguration configurationWithPointSize:22 weight:NSFontWeightMedium];
  arrow.contentTintColor = accent;
  arrow.frame = NSMakeRect(right ? width - 40 : 12, 18, 28, 28);
  [card addSubview:arrow];

  auto *progress = [[[NSView alloc] initWithFrame:NSMakeRect(right ? 14 : width - 14, 5, 0, 2)] autorelease];
  progress.wantsLayer = YES;
  progress.layer.backgroundColor = accent.CGColor;
  [card addSubview:progress];
  [NSAnimationContext runAnimationGroup:^(NSAnimationContext *context) {
    context.duration = kDisplayDragHoldSeconds;
    [[progress animator] setFrame:NSMakeRect(14, 5, width - 28, 2)];
  }];
  return panel;
}

} // namespace

void showDisplayDrag(DisplayRect source, DisplayRect destination, bool right)
{
  dispatch_async(dispatch_get_main_queue(), ^{
    static NSPanel *hint = nil;
    [hint orderOut:nil];
    [hint release];
    hint = nil;
    if (!source.w) {
      return;
    }

    NSScreen *from = screenFor(source);
    NSScreen *to = screenFor(destination);
    if (!from || !to || from == to) {
      return;
    }
    hint = makeHint(to.localizedName, right);
    const NSRect area = NSInsetRect(from.visibleFrame, 22, 12);
    const auto x = right ? NSMaxX(area) - NSWidth(hint.frame) : NSMinX(area);
    const auto y = std::clamp(
        NSEvent.mouseLocation.y - NSHeight(hint.frame) / 2, NSMinY(area),
        std::max(NSMinY(area), NSMaxY(area) - NSHeight(hint.frame))
    );
    [hint setFrameOrigin:NSMakePoint(x, y)];
    [hint orderFrontRegardless];
  });
}

} // namespace deskflow
