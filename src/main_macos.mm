#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>

#include "demo.h"
#include "demo_fonts.h"

#include <algorithm>
#include <cassert>
#include <memory>

static ui_input g_input = {};

static CGFloat color_channel(float value)
{
  return static_cast<CGFloat>(std::max(0.0f, std::min(value, 255.0f)) / 255.0f);
}

static NSColor* ns_color(ui_color color)
{
  return [NSColor colorWithCalibratedRed:color_channel(color.m_r)
                                  green:color_channel(color.m_g)
                                   blue:color_channel(color.m_b)
                                  alpha:color_channel(color.m_a)];
}

static NSCursor* hidden_cursor()
{
  static NSCursor* cursor = nil;

  if (!cursor)
  {
    NSImage* image = [[NSImage alloc] initWithSize:NSMakeSize(1.0, 1.0)];
    cursor = [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(0.0, 0.0)];
    [image release];
  }

  return cursor;
}

struct macos_face
{
  NSFont* font;
  float height;

  explicit macos_face(ui_font style)
  {
    NSFontManager* manager = [NSFontManager sharedFontManager];
    NSString* family = [NSString stringWithUTF8String:style.m_family];
    NSFont* face = family ? [manager fontWithFamily:family traits:0 weight:5 size:style.m_size] : nil;
    if (!face && family)
      face = [NSFont fontWithName:family size:style.m_size];
    if (!face)
      face = [NSFont systemFontOfSize:style.m_size];
    if (style.m_bold)
      face = [manager convertFont:face toHaveTrait:NSBoldFontMask];
    if (style.m_italic)
      face = [manager convertFont:face toHaveTrait:NSItalicFontMask];

    font = [face retain];
    height = static_cast<float>(std::ceil([@"Ag" sizeWithAttributes:@{ NSFontAttributeName: font }].height));
  }

  ~macos_face() { [font release]; }

  float measure(const char* text) const
  {
    NSString* string = [NSString stringWithUTF8String:text];
    return static_cast<float>([string sizeWithAttributes:@{ NSFontAttributeName: font }].width);
  }
};

class ui_macos_wrapper : public ui_draw
{
  CGContextRef m_context = nullptr;
  demo_fonts<macos_face> m_fonts;
  bool m_clipped = false;

public:
  void set_context(CGContextRef context)
  {
    if (m_clipped)
      apply_clip(nullptr);
    m_context = context;
  }

  bool draw_texture(const void* native, ui_dimension dest, ui_dimension uv) override
  {
    if (!native || dest.m_w <= 0.f || dest.m_h <= 0.f || uv.m_w <= 0.f || uv.m_h <= 0.f)
      return false;

    NSImage* image = (NSImage*)native;
    NSSize size = image.size;
    if (size.width <= 0 || size.height <= 0)
      return false;

    // NSImage source rectangles have a bottom-left origin even in a flipped view.
    NSRect source = NSMakeRect(uv.m_x * size.width, (1.0 - uv.m_y - uv.m_h) * size.height,
      uv.m_w * size.width, uv.m_h * size.height);
    [NSGraphicsContext saveGraphicsState];
    [[NSGraphicsContext currentContext] setImageInterpolation:NSImageInterpolationNone];
    [image drawInRect:NSMakeRect(dest.m_x, dest.m_y, dest.m_w, dest.m_h)
             fromRect:source
            operation:NSCompositingOperationSourceOver
             fraction:1.0
       respectFlipped:YES
                hints:nil];
    [NSGraphicsContext restoreGraphicsState];
    return true;
  }

protected:
  float apply_font(ui_font font) override
  {
    return m_fonts.select(font);
  }

  virtual void impl_draw_line(float x0, float y0, float x1, float y1, ui_color color) override
  {
    assert(m_context);

    CGContextSetStrokeColorWithColor(m_context, ns_color(color).CGColor);
    CGContextSetLineWidth(m_context, 1.0);
    CGContextMoveToPoint(m_context, x0, y0);
    CGContextAddLineToPoint(m_context, x1, y1);
    CGContextStrokePath(m_context);
  }

  virtual void impl_draw_rectangle(ui_dimension dimension, ui_color color) override
  {
    assert(m_context);

    CGContextSetFillColorWithColor(m_context, ns_color(color).CGColor);
    CGContextFillRect(m_context, CGRectMake(dimension.m_x, dimension.m_y, dimension.m_w, dimension.m_h));
  }

  virtual void impl_draw_text(const char* text, float x, float y, ui_color color) override
  {
    NSString* string = [NSString stringWithUTF8String:text];
    NSDictionary* attributes = @{
      NSFontAttributeName: m_fonts.current().font,
      NSForegroundColorAttributeName: ns_color(color)
    };

    [string drawAtPoint:NSMakePoint(x, y) withAttributes:attributes];
  }

  virtual float impl_measure_text(const char* text) override
  {
    return m_fonts.measure(text);
  }

  // CGContext clipping is destructive, so wrap it in a saved graphics state
  // that gets restored whenever the clip rect changes or clears.
  //
  virtual void apply_clip(const ui_dimension* clip) override
  {
    assert(m_context);

    if (m_clipped)
    {
      CGContextRestoreGState(m_context);
      m_clipped = false;
    }

    if (clip)
    {
      CGContextSaveGState(m_context);
      CGContextClipToRect(m_context, CGRectMake(clip->m_x, clip->m_y, clip->m_w, clip->m_h));
      m_clipped = true;
    }
  }
};

static std::shared_ptr<ui_macos_wrapper> g_draw;

static void send_input()
{
  g_input.handled = false;
  demo_input(g_input);
  g_input.key = ui_key_none;
  g_input.text.clear();
  g_input.mouse.wheel_delta = 0.f;
  g_input.focus_lost = false;
}

static void modifiers(NSEvent* event)
{
  const auto flags = event.modifierFlags;
  g_input.shift = (flags & NSEventModifierFlagShift) != 0;
  g_input.ctrl = (flags & (NSEventModifierFlagControl | NSEventModifierFlagCommand)) != 0;
  g_input.alt = (flags & NSEventModifierFlagOption) != 0;
  g_input.keymap.keys[ui_key_shift].down = g_input.shift;
  g_input.keymap.keys[ui_key_ctrl].down = g_input.ctrl;
  g_input.keymap.keys[ui_key_alt].down = g_input.alt;
}

static int logical_key(NSEvent* event)
{
  NSString* chars = event.charactersIgnoringModifiers;
  if (chars.length == 1)
  {
    unichar c = [chars characterAtIndex:0];
    if (c >= 'a' && c <= 'z')
      return c - 'a' + 'A';
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
      return c;
  }

  // Physical fallback for shifted digits, non-Latin layouts and VK_OEM keys.
  static const unsigned char ansi[] = {
    'A', 'S', 'D', 'F', 'H', 'G', 'Z', 'X', 'C', 'V', 0, 'B', 'Q', 'W', 'E', 'R',
    'Y', 'T', '1', '2', '3', '4', '6', '5', 0xbb, '9', '7', 0xbd, '8', '0', 0xdd, 'O',
    'U', 0xdb, 'I', 'P', ui_key_enter, 'L', 'J', 0xde, 'K', 0xba, 0xdc, 0xbc, 0xbf, 'N', 'M', 0xbe,
    ui_key_tab, ui_key_space, 0xc0, ui_key_backspace, 0, ui_key_escape
  };
  if (event.keyCode < sizeof(ansi))
    return ansi[event.keyCode];

  switch (event.keyCode)
  {
  case kVK_ANSI_KeypadEnter: return ui_key_enter;
  case kVK_Help: return ui_key_insert;
  case kVK_ForwardDelete: return ui_key_delete;
  case kVK_Home: return ui_key_home;
  case kVK_End: return ui_key_end;
  case kVK_PageUp: return ui_key_page_up;
  case kVK_PageDown: return ui_key_page_down;
  case kVK_LeftArrow: return ui_key_left;
  case kVK_RightArrow: return ui_key_right;
  case kVK_UpArrow: return ui_key_up;
  case kVK_DownArrow: return ui_key_down;
  case kVK_F1: return ui_key_f1;
  case kVK_F2: return ui_key_f1 + 1;
  case kVK_F3: return ui_key_f1 + 2;
  case kVK_F4: return ui_key_f1 + 3;
  case kVK_F5: return ui_key_f1 + 4;
  case kVK_F6: return ui_key_f1 + 5;
  case kVK_F7: return ui_key_f1 + 6;
  case kVK_F8: return ui_key_f1 + 7;
  case kVK_F9: return ui_key_f1 + 8;
  case kVK_F10: return ui_key_f1 + 9;
  case kVK_F11: return ui_key_f1 + 10;
  case kVK_F12: return ui_key_f12;
  default: return ui_key_none;
  }
}

@interface BadUIView : NSView <NSWindowDelegate, NSTextInputClient>
{
  NSAttributedString* marked;
  NSRange selection;
  BOOL cursorHidden;
}
@end

@implementation BadUIView

- (BOOL)isFlipped
{
  return YES;
}

- (BOOL)acceptsFirstResponder
{
  return YES;
}

- (void)viewDidMoveToWindow
{
  [super viewDidMoveToWindow];
  [self.window setDelegate:self];
  [self.window makeFirstResponder:self];
  [self.window setAcceptsMouseMovedEvents:YES];
}

- (void)windowDidResignKey:(NSNotification*)notification
{
  [self unmarkText];
  [[self inputContext] discardMarkedText];
  g_input = ui_input{};
  g_input.focus_lost = true;
  send_input();
}

- (void)resetCursorRects
{
  cursorHidden = demo_hide_cursor();
  if (cursorHidden)
    [self addCursorRect:self.bounds cursor:hidden_cursor()];
}

- (void)redraw:(NSTimer*)timer
{
  if (cursorHidden != demo_hide_cursor())
    [self.window invalidateCursorRectsForView:self];
  [self setNeedsDisplay:YES];
}

- (void)drawRect:(NSRect)dirtyRect
{
  CGContextRef context = [[NSGraphicsContext currentContext] CGContext];
  CGContextSetFillColorWithColor(context, [NSColor colorWithCalibratedRed:0.26 green:0.27 blue:0.32 alpha:1.0].CGColor);
  CGContextFillRect(context, NSRectToCGRect(self.bounds));

  g_draw->set_context(context);
  NSRect bounds = self.bounds;
  demo_frame(g_draw, ui_dimension(bounds.origin.x, bounds.origin.y, bounds.size.width, bounds.size.height), 1.f);
  g_draw->set_context(nullptr);
}

- (void)updateMouse:(NSEvent*)event
{
  modifiers(event);
  NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
  g_input.mouse.pos_x = point.x;
  g_input.mouse.pos_y = point.y;
  send_input();
}

- (void)mouseMoved:(NSEvent*)event
{
  [self updateMouse:event];
}

- (void)mouseDragged:(NSEvent*)event
{
  [self updateMouse:event];
}

- (void)rightMouseDragged:(NSEvent*)event
{
  [self updateMouse:event];
}

- (void)otherMouseDragged:(NSEvent*)event
{
  if (event.buttonNumber == 2)
    [self updateMouse:event];
}

- (void)mouseDown:(NSEvent*)event
{
  if ([self hasMarkedText])
  {
    [self unmarkText];
    [[self inputContext] discardMarkedText];
  }
  g_input.mouse.buttons[ui_button_left] = true;
  [self updateMouse:event];
}

- (void)mouseUp:(NSEvent*)event
{
  g_input.mouse.buttons[ui_button_left] = false;
  [self updateMouse:event];
}

- (void)rightMouseDown:(NSEvent*)event
{
  g_input.mouse.buttons[ui_button_right] = true;
  [self updateMouse:event];
}

- (void)rightMouseUp:(NSEvent*)event
{
  g_input.mouse.buttons[ui_button_right] = false;
  [self updateMouse:event];
}

- (void)otherMouseDown:(NSEvent*)event
{
  if (event.buttonNumber != 2)
    return;
  g_input.mouse.buttons[ui_button_middle] = true;
  [self updateMouse:event];
}

- (void)otherMouseUp:(NSEvent*)event
{
  if (event.buttonNumber != 2)
    return;
  g_input.mouse.buttons[ui_button_middle] = false;
  [self updateMouse:event];
}

- (void)scrollWheel:(NSEvent*)event
{
  g_input.mouse.wheel_delta = static_cast<float>(event.scrollingDeltaY) * (event.hasPreciseScrollingDeltas ? 1.f : 40.f);
  [self updateMouse:event];
}

- (void)flagsChanged:(NSEvent*)event
{
  const bool shift = g_input.shift, ctrl = g_input.ctrl, alt = g_input.alt;
  modifiers(event);
  if (g_input.shift && !shift)
    g_input.key = ui_key_shift;
  else if (g_input.ctrl && !ctrl)
    g_input.key = ui_key_ctrl;
  else if (g_input.alt && !alt)
    g_input.key = ui_key_alt;
  if (g_input.key)
    send_input();
}

- (void)keyDown:(NSEvent*)event
{
  modifiers(event);
  int key = logical_key(event);
  if (key)
  {
    g_input.keymap.keys[key].down = true;
    if (![self hasMarkedText])
    {
      g_input.key = key;
      send_input();
    }
  }
  // Only the input context can commit text (including dead keys and IMEs).
  if (!g_input.ctrl)
    [[self inputContext] handleEvent:event];
}

- (void)keyUp:(NSEvent*)event
{
  modifiers(event);
  int key = logical_key(event);
  if (key)
    g_input.keymap.keys[key].down = false;
}

- (void)insertText:(id)text replacementRange:(NSRange)range
{
  [self unmarkText];
  NSString* string = [text isKindOfClass:[NSAttributedString class]] ? [text string] : text;
  if (!string.length)
    return;
  unichar ch = [string characterAtIndex:0];
  if (ch < 0x20 || (ch >= 0x7f && ch < 0xa0) || (ch >= NSUpArrowFunctionKey && ch <= NSModeSwitchFunctionKey))
    return;
  const char* utf8 = string.UTF8String;
  if (utf8)
  {
    g_input.text.assign(utf8);
    send_input();
  }
}

- (void)doCommandBySelector:(SEL)command
{
  // Navigation and editing commands already went through keyDown:.
  if (command == @selector(cancelOperation:))
    [self unmarkText];
}

- (void)setMarkedText:(id)text selectedRange:(NSRange)selected replacementRange:(NSRange)replacement
{
  NSAttributedString* value = [text isKindOfClass:[NSAttributedString class]] ?
    [text copy] : [[NSAttributedString alloc] initWithString:text];
  [marked release];
  marked = value;
  selection = selected;
}

- (BOOL)hasMarkedText { return marked.length != 0; }
- (NSRange)markedRange { return NSMakeRange([self hasMarkedText] ? 0 : NSNotFound, marked.length); }
- (NSRange)selectedRange { return selection; }
- (NSArray*)validAttributesForMarkedText { return @[]; }

- (void)unmarkText
{
  [marked release];
  marked = nil;
  selection = NSMakeRange(0, 0);
}

- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actual
{
  NSRange part = NSIntersectionRange(range, NSMakeRange(0, marked.length));
  if (actual)
    *actual = part;
  return part.length ? [marked attributedSubstringFromRange:part] : nil;
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point
{
  // The host receives committed strings, not a native backing document.
  return NSNotFound;
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actual
{
  if (actual)
    *actual = selection;
  NSRect anchor = NSMakeRect(g_input.mouse.pos_x, g_input.mouse.pos_y, 1, 16);
  return [self.window convertRectToScreen:[self convertRect:anchor toView:nil]];
}

- (void)dealloc
{
  [marked release];
  [super dealloc];
}

@end

@interface AppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation AppDelegate

- (void)applicationWillTerminate:(NSNotification*)notification
{
  demo_shutdown();
  g_draw.reset();
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender
{
  return YES;
}

@end

int main(int argc, char** argv)
{
  @autoreleasepool
  {
    [NSApplication sharedApplication];
    demo_init();
    g_draw = std::make_shared<ui_macos_wrapper>();
    AppDelegate* delegate = [[AppDelegate alloc] init];
    [NSApp setDelegate:delegate];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

    NSRect frame = NSMakeRect(0, 0, 1000, 600);
    NSWindow* window = [[NSWindow alloc] initWithContentRect:frame
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    [window setTitle:@"Bad UI Demo"];
    [window center];

    BadUIView* view = [[BadUIView alloc] initWithFrame:frame];
    [window setContentView:view];
    [view release];
    [window makeKeyAndOrderFront:nil];

    [NSTimer scheduledTimerWithTimeInterval:(1.0 / 60.0)
                                     target:view
                                   selector:@selector(redraw:)
                                   userInfo:nil
                                    repeats:YES];

    [NSApp activateIgnoringOtherApps:YES];
    [NSApp run];
  }

  return 0;
}
