/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SplitDisplaySwitchTests.h"

#include "../deskflow/MockKeyState.h"
#include "base/Event.h"
#include "base/IEventQueue.h"
#include "deskflow/Computer.h"
#include "deskflow/Displays.h"
#include "deskflow/OptionTypes.h"
#include "deskflow/PhysicalKeyboard.h"
#include "deskflow/PlatformComputer.h"
#include "server/BaseClientProxy.h"
#include "server/Config.h"
#include "server/PrimaryClient.h"
#include "server/Server.h"

#include <QTest>

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using deskflow::DisplayRect;
using deskflow::server::Config;

namespace {

using Point = std::pair<int32_t, int32_t>;

const std::string kWindows = "Windows-PC";
const std::string kMac = "MacBook-Air";

// [ MacBook built-in ] [ Windows ] [ Mac external ]
const DisplayRect kWindowsShape{0, 0, 1920, 1080};
const DisplayRect kBuiltIn{0, 0, 1440, 900};
const DisplayRect kExternal{1440, -180, 2560, 1440};
const DisplayRect kMacShape{0, -180, 4000, 1440};

//! Keeps handlers so a test can deliver events, and records the switches the server announces.
class DeskEventQueue : public IEventQueue
{
public:
  bool dispatchEvent(const Event &event) override
  {
    const auto handler = m_handlers.find({event.getType(), event.getTarget()});
    if (handler == m_handlers.end()) {
      return false;
    }
    handler->second(event);
    return true;
  }

  void addHandler(EventTypes type, void *target, const EventHandler &handler) override
  {
    m_handlers[{type, target}] = handler;
  }

  void removeHandler(EventTypes type, void *target) override
  {
    m_handlers.erase({type, target});
  }

  void removeHandlers(void *target) override
  {
    std::erase_if(m_handlers, [target](const auto &entry) { return entry.first.second == target; });
  }

  int loop() override
  {
    return 0;
  }

  void adoptBuffer(IEventQueueBuffer *) override
  {
  }

  bool getEvent(Event &, double) override
  {
    return false;
  }

  void addEvent(Event &&event) override
  {
    if (event.getType() == EventTypes::ServerComputerSwitched) {
      switches.push_back(static_cast<Server::SwitchToComputerInfo *>(event.getDataObject())->m_computer);
    }
    Event::deleteData(event);
  }

  EventQueueTimer *newTimer(double, void *) override
  {
    return timer();
  }

  EventQueueTimer *newOneShotTimer(double, void *) override
  {
    return timer();
  }

  void deleteTimer(EventQueueTimer *) override
  {
    timerPending = false;
  }

  void waitForReady() const override
  {
  }

  void *getSystemTarget() override
  {
    return this;
  }

  std::vector<std::string> switches;
  bool timerPending = false;

private:
  EventQueueTimer *timer()
  {
    timerPending = true;
    // the server only compares the timer with null
    return reinterpret_cast<EventQueueTimer *>(&m_timerToken);
  }

  std::map<std::pair<EventTypes, void *>, EventHandler> m_handlers;
  int m_timerToken = 0;
};

//! The Windows computer that runs the server.
class FakeWindows : public PlatformComputer
{
public:
  explicit FakeWindows(IEventQueue *events) : PlatformComputer(events), m_keyState(*events)
  {
  }

  std::optional<uint32_t> revision;
  std::string bitmap;
  mutable int reads = 0;
  bool readable = true;
  bool canLeaveNow = true;
  ButtonID heldButton = kButtonNone;
  std::vector<Point> warps;

  void *getEventTarget() const override
  {
    return const_cast<FakeWindows *>(this);
  }
  std::optional<uint32_t> singleClipboardSequence() const override
  {
    return revision;
  }
  bool getClipboard(ClipboardID id, IClipboard *dst) const override
  {
    ++reads;
    if (!readable || bitmap.empty())
      return false;
    dst->open(0);
    dst->empty();
    dst->add(IClipboard::Format::Bitmap, !revision && id == kClipboardSelection ? "selection" : bitmap);
    dst->close();
    return true;
  }
  void getShape(int32_t &x, int32_t &y, int32_t &w, int32_t &h) const override
  {
    x = kWindowsShape.x;
    y = kWindowsShape.y;
    w = kWindowsShape.w;
    h = kWindowsShape.h;
  }
  void getCursorPos(int32_t &x, int32_t &y) const override
  {
    getCursorCenter(x, y);
  }
  void reconfigure(uint32_t) override
  {
  }
  uint32_t activeSides() override
  {
    return 0;
  }
  void warpCursor(int32_t x, int32_t y) override
  {
    warps.emplace_back(x, y);
  }
  uint32_t registerHotKey(KeyID, KeyModifierMask) override
  {
    return 1;
  }
  void unregisterHotKey(uint32_t) override
  {
  }
  void fakeInputBegin() override
  {
  }
  void fakeInputEnd() override
  {
  }
  int32_t getJumpZoneSize() const override
  {
    return 1;
  }
  bool isAnyMouseButtonDown(uint32_t &id) const override
  {
    id = heldButton;
    return heldButton != kButtonNone;
  }
  void getCursorCenter(int32_t &x, int32_t &y) const override
  {
    x = kWindowsShape.w / 2;
    y = kWindowsShape.h / 2;
  }
  void fakeMouseButton(ButtonID, bool) override
  {
  }
  void fakeMouseMove(int32_t, int32_t) override
  {
  }
  void fakeMouseRelativeMove(int32_t, int32_t) const override
  {
  }
  void fakeMouseWheel(ScrollDelta) const override
  {
  }
  void enable() override
  {
  }
  void disable() override
  {
  }
  void enter() override
  {
  }
  bool canLeave() override
  {
    return canLeaveNow;
  }
  void leave() override
  {
  }
  bool setClipboard(ClipboardID, const IClipboard *) override
  {
    return true;
  }
  void checkClipboards() override
  {
  }
  void openScreensaver(bool) override
  {
  }
  void closeScreensaver() override
  {
  }
  void screensaver(bool) override
  {
  }
  void resetOptions() override
  {
  }
  void setOptions(const OptionsList &) override
  {
  }
  void setSequenceNumber(uint32_t) override
  {
  }
  bool isPrimary() const override
  {
    return true;
  }
  std::string getSecureInputApp() const override
  {
    return {};
  }

protected:
  void updateButtons() override
  {
  }
  IKeyState *getKeyState() const override
  {
    return const_cast<MockKeyState *>(&m_keyState);
  }
  void handleSystemEvent(const Event &) override
  {
  }

private:
  MockKeyState m_keyState;
};

//! The Mac, as the server sees it through its connection.
class FakeMac : public BaseClientProxy
{
public:
  explicit FakeMac(const FakeWindows &windows) : BaseClientProxy(kMac), source(windows)
  {
  }

  DisplayRect shape = kMacShape;
  std::vector<DisplayRect> displays;
  Point cursor;
  std::vector<Point> enters;
  std::vector<std::string> images;
  std::vector<int> readsAtEntry;
  const FakeWindows &source;
  bool shared = true;
  bool hasSingleClipboard() const override
  {
    return shared;
  }
  bool dirty[kClipboardEnd] = {true, true};
  std::vector<bool> leftButton;
  std::vector<uint32_t> hints;
  std::vector<std::pair<KeyButton, bool>> keys;

  void physicalKey(KeyButton scan, bool down) override
  {
    keys.emplace_back(scan, down);
  }

  std::vector<DisplayRect> getDisplays() const override
  {
    return displays;
  }
  void *getEventTarget() const override
  {
    return const_cast<FakeMac *>(this);
  }
  bool getClipboard(ClipboardID, IClipboard *) const override
  {
    return false;
  }
  void getShape(int32_t &x, int32_t &y, int32_t &w, int32_t &h) const override
  {
    x = shape.x;
    y = shape.y;
    w = shape.w;
    h = shape.h;
  }
  void getCursorPos(int32_t &x, int32_t &y) const override
  {
    x = cursor.first;
    y = cursor.second;
  }
  void enter(int32_t x, int32_t y, uint32_t, KeyModifierMask, bool) override
  {
    readsAtEntry.push_back(source.reads);
    enters.emplace_back(x, y);
    cursor = {x, y};
  }
  bool leave() override
  {
    return true;
  }
  void setClipboard(ClipboardID id, const IClipboard *clipboard) override
  {
    if (!dirty[id])
      return;
    dirty[id] = false;
    clipboard->open(0);
    if (clipboard->has(IClipboard::Format::Bitmap))
      images.push_back(clipboard->get(IClipboard::Format::Bitmap));
    clipboard->close();
  }
  void grabClipboard(ClipboardID id) override
  {
    dirty[id] = true;
  }
  void setClipboardDirty(ClipboardID id, bool value) override
  {
    dirty[id] = value;
  }
  void keyDown(KeyID, KeyModifierMask, KeyButton, const std::string &) override
  {
  }
  void keyRepeat(KeyID, KeyModifierMask, int32_t, KeyButton, const std::string &) override
  {
  }
  void keyUp(KeyID, KeyModifierMask, KeyButton) override
  {
  }
  void mouseDown(ButtonID id) override
  {
    if (id == kButtonLeft)
      leftButton.push_back(true);
  }
  void mouseUp(ButtonID id) override
  {
    if (id == kButtonLeft)
      leftButton.push_back(false);
  }
  void mouseMove(int32_t x, int32_t y) override
  {
    cursor = {x, y};
  }
  void mouseRelativeMove(int32_t, int32_t) override
  {
  }
  void mouseWheel(int32_t, int32_t) override
  {
  }
  void screensaver(bool) override
  {
  }
  void resetOptions() override
  {
  }
  void setOptions(const OptionsList &options) override
  {
    if (options.size() == 2 && options.front() == kOptionDisplayDrag) {
      hints.push_back(options.back());
    }
  }
  void sendDragInfo(uint32_t, const char *, size_t) override
  {
  }
  void fileChunkSending(uint8_t, char *, size_t) override
  {
  }
  std::string getSecureInputApp() const override
  {
    return {};
  }
  void secureInputNotification(const std::string &) const override
  {
  }
  deskflow::IStream *getStream() const override
  {
    return nullptr;
  }
};

enum class Layout
{
  //! [ MacBook-Air#1 ] [ Windows-PC ] [ MacBook-Air#2 ]
  Split,
  //! [ MacBook-Air ] [ Windows-PC ]
  Whole,
  //! [ Windows-PC ] [ MacBook-Air#2 ], with no cell for the built-in display
  ExternalOnly
};

void writeLayout(Config &config, Layout layout, int switchDelayMs)
{
  using enum Direction;
  config.addComputer(kWindows);
  config.addComputer(kMac);
  if (switchDelayMs > 0) {
    config.addOption("", kOptionComputerSwitchDelay, switchDelayMs);
  }
  if (layout == Layout::Split) {
    config.addDisplayCell(kMac, 1);
    config.addDisplayCell(kMac, 2);
    config.connect(kWindows, Left, 0.0f, 1.0f, "MacBook-Air#1", 0.0f, 1.0f);
    config.connect(kWindows, Right, 0.0f, 1.0f, "MacBook-Air#2", 0.0f, 1.0f);
    config.connect("MacBook-Air#1", Right, 0.0f, 1.0f, kWindows, 0.0f, 1.0f);
    config.connect("MacBook-Air#2", Left, 0.0f, 1.0f, kWindows, 0.0f, 1.0f);
  } else if (layout == Layout::ExternalOnly) {
    config.addDisplayCell(kMac, 2);
    config.connect(kWindows, Right, 0.0f, 1.0f, "MacBook-Air#2", 0.0f, 1.0f);
    config.connect("MacBook-Air#2", Left, 0.0f, 1.0f, kWindows, 0.0f, 1.0f);
  } else {
    config.connect(kWindows, Left, 0.0f, 1.0f, kMac, 0.0f, 1.0f);
    config.connect(kMac, Right, 0.0f, 1.0f, kWindows, 0.0f, 1.0f);
  }
}

//! A running server on Windows with the Mac connected.
struct Desk
{
  DeskEventQueue events;
  Config config{&events};
  FakeWindows *windows = new FakeWindows(&events); // owned by computer
  deskflow::Computer computer{windows, &events};
  PrimaryClient primary{kWindows, &computer};
  FakeMac *mac = new FakeMac(*windows); // owned by the server once adopted
  std::unique_ptr<Server> server;

  explicit Desk(Layout layout, std::vector<DisplayRect> macDisplays = {kBuiltIn, kExternal}, int switchDelayMs = 0)
  {
    writeLayout(config, layout, switchDelayMs);
    server = std::make_unique<Server>(config, &primary, &computer, &events);
    mac->displays = std::move(macDisplays);
    server->adoptClient(mac);
  }

  ~Desk()
  {
    events.dispatchEvent(Event(EventTypes::ClientProxyDisconnected, mac->getEventTarget()));
    server.reset();
  }

  Desk(const Desk &) = delete;
  Desk &operator=(const Desk &) = delete;

  //! Replaces the layout the way a config reload does: in place, then tells the server.
  void reload(Layout layout)
  {
    Config fresh(&events);
    writeLayout(fresh, layout, 0);
    config = fresh;
    QVERIFY(server->setConfig(config));
  }

  //! The mouse moves to x, y while the cursor is on Windows.
  void moveOnWindows(int32_t x, int32_t y)
  {
    send(EventTypes::PrimaryComputerMotionOnPrimary, x, y);
  }

  //! The mouse moves by dx, dy while the cursor is on the Mac.
  void moveOnMac(int32_t dx, int32_t dy)
  {
    send(EventTypes::PrimaryComputerMotionOnSecondary, dx, dy);
  }

  void button(bool down, ButtonID id = kButtonLeft)
  {
    windows->heldButton = down ? id : kButtonNone;
    const auto type = down ? EventTypes::PrimaryComputerButtonDown : EventTypes::PrimaryComputerButtonUp;
    const Event event(type, config.getInputFilter(), IPlatformComputer::ButtonInfo::alloc(id, 0));
    const bool dispatched = events.dispatchEvent(event);
    Event::deleteData(event);
    QVERIFY(dispatched);
  }

  void finishSwitchDelay()
  {
    QVERIFY(events.timerPending);
    events.dispatchEvent(Event(EventTypes::Timer, server.get()));
  }

  void hotkeySwitchToMac()
  {
    // the input filter sends the info as plain data and the server only reads it
    Server::SwitchToComputerInfo info(kMac);
    events.dispatchEvent(Event(
        EventTypes::ServerSwitchToComputer, config.getInputFilter(), static_cast<void *>(&info),
        Event::EventFlags::DontFreeData
    ));
  }

  void screensaver(bool on)
  {
    const auto type = on ? EventTypes::PrimaryScreenSaverActivated : EventTypes::PrimaryScreenSaverDeactivated;
    events.dispatchEvent(Event(type, primary.getEventTarget()));
  }

  //! The Mac reports a new shape, display list or cursor position.
  void macShapeChanged()
  {
    events.dispatchEvent(Event(EventTypes::ComputerShapeChanged, mac->getEventTarget()));
  }

private:
  void send(EventTypes type, int32_t x, int32_t y)
  {
    const Event event(type, primary.getEventTarget(), IPlatformComputer::MotionInfo::alloc(x, y));
    events.dispatchEvent(event);
    Event::deleteData(event);
  }
};

using Switches = std::vector<std::string>;

} // namespace

void SplitDisplaySwitchTests::initTestCase()
{
  // keep the settings the server reads away from the user's own
  QVERIFY(m_settingsDir.isValid());
  qputenv("XDG_CONFIG_HOME", m_settingsDir.path().toUtf8());
  qputenv("XDG_STATE_HOME", m_settingsDir.path().toUtf8());
}

void SplitDisplaySwitchTests::screenshotFollowsEntryAndIsReadOnce()
{
  Desk desk(Layout::Split);
  desk.windows->revision = 42;
  desk.windows->bitmap = "image";
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.mac->readsAtEntry, std::vector<int>{0});
  QCOMPARE(desk.mac->images, std::vector<std::string>{"image"});
  desk.moveOnMac(100, 0);
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.windows->reads, 1);
  QCOMPARE(desk.mac->images.size(), 1u);

  desk.moveOnMac(100, 0);
  desk.windows->revision = 43;
  desk.windows->bitmap = "other";
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.mac->images, std::vector<std::string>({"image", "other"}));
}

void SplitDisplaySwitchTests::unknownClipboardSequenceAlwaysReads()
{
  Desk desk(Layout::Whole, {});
  desk.windows->revision = 0;
  desk.windows->bitmap = "one";
  desk.moveOnWindows(0, 540);
  desk.moveOnMac(100, 0);
  desk.windows->bitmap = "two";
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.windows->reads, 2);
  QCOMPARE(desk.mac->images, std::vector<std::string>({"one", "two"}));
}

void SplitDisplaySwitchTests::independentSelectionRemainsSeparate()
{
  Desk desk(Layout::Split);
  desk.windows->bitmap = "clipboard";
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.windows->reads, 2);
  QCOMPARE(desk.mac->images, std::vector<std::string>({"clipboard", "selection"}));
}

void SplitDisplaySwitchTests::legacyClientReceivesBothIdsFromOneRead()
{
  Desk desk(Layout::Split);
  desk.mac->shared = false;
  desk.windows->revision = 10;
  desk.windows->bitmap = "one";
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.windows->reads, 1);
  QCOMPARE(desk.mac->images, std::vector<std::string>({"one", "one"}));
}

void SplitDisplaySwitchTests::clipboardGrabAfterEntrySendsOneImage()
{
  Desk desk(Layout::Split);
  desk.windows->revision = 10;
  desk.moveOnWindows(0, 540);
  desk.windows->bitmap = "late";
  desk.windows->revision = 11;
  for (ClipboardID id = 0; id < kClipboardEnd; ++id) {
    IComputer::ClipboardInfo info{id, 1};
    QVERIFY(desk.events.dispatchEvent(Event(
        EventTypes::ClipboardGrabbed, desk.primary.getEventTarget(), static_cast<void *>(&info),
        Event::EventFlags::DontFreeData
    )));
  }
  QCOMPARE(desk.windows->reads, 2);
  QCOMPARE(desk.mac->images, std::vector<std::string>{"late"});
}

void SplitDisplaySwitchTests::failedClipboardReadRetriesAndOversizeIsNotSent()
{
  Desk desk(Layout::Split);
  desk.config.addOption("", kOptionClipboardSharingSize, 1);
  QVERIFY(desk.server->setConfig(desk.config));
  desk.windows->revision = 1;
  desk.windows->bitmap = "first";
  desk.windows->readable = false;
  desk.moveOnWindows(0, 540);
  QVERIFY(desk.mac->images.empty());
  desk.moveOnMac(100, 0);
  desk.windows->readable = true;
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.mac->images, std::vector<std::string>{"first"});
  desk.moveOnMac(100, 0);
  desk.windows->revision = 2;
  desk.windows->bitmap.assign(1024, 'x');
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.mac->images.size(), 1u);
  desk.moveOnMac(100, 0);
  const int reads = desk.windows->reads;
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.windows->reads, reads);
  QCOMPARE(desk.mac->images.size(), 1u);
  desk.moveOnMac(100, 0);

  Config larger(&desk.events);
  writeLayout(larger, Layout::Split, 0);
  larger.addOption("", kOptionClipboardSharingSize, 2);
  desk.config = larger;
  QVERIFY(desk.server->setConfig(desk.config));
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.mac->images, std::vector<std::string>({"first", desk.windows->bitmap}));
  desk.moveOnMac(100, 0);
  desk.windows->revision = 3;
  desk.windows->bitmap = "first";
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.mac->images, std::vector<std::string>({"first", std::string(1024, 'x'), "first"}));
}

void SplitDisplaySwitchTests::dragAcrossWindows_keepsButtonAndFocusOnMac()
{
  Desk desk(Layout::Split);
  desk.moveOnWindows(0, 540);
  desk.moveOnMac(-200, 0);
  desk.button(true);
  desk.moveOnMac(192, 0);
  QVERIFY(desk.events.timerPending);
  desk.moveOnMac(50, 10);
  QVERIFY(kBuiltIn.contains(desk.mac->cursor.first, desk.mac->cursor.second));
  QCOMPARE(desk.mac->hints, std::vector<uint32_t>{kDisplayDragRight | 0x0102u});
  const auto y = desk.mac->cursor.second;
  desk.finishSwitchDelay();
  QVERIFY(kExternal.contains(desk.mac->cursor.first, desk.mac->cursor.second));
  QCOMPARE(desk.mac->cursor.second, y);
  QCOMPARE(desk.mac->leftButton, std::vector<bool>{true});
  QCOMPARE(desk.mac->enters.size(), 1u);

  // Return in the same drag, above the shorter display's top edge.
  desk.moveOnMac(-1275, -1000);
  QCOMPARE(desk.mac->hints, std::vector<uint32_t>({kDisplayDragRight | 0x0102u, 0, 0x0201u}));
  desk.finishSwitchDelay();
  QVERIFY(kBuiltIn.contains(desk.mac->cursor.first, desk.mac->cursor.second));
  desk.button(false);
  QCOMPARE(desk.mac->hints.back(), 0u);
  QCOMPARE(desk.mac->leftButton, std::vector<bool>({true, false}));
  QCOMPARE(desk.events.switches, Switches({kMac}));

  desk.moveOnMac(1440, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::dragAwayOrRelease_cancelsTransfer()
{
  Desk desk(Layout::Split);
  desk.moveOnWindows(1919, 540);
  desk.moveOnMac(200, 0);
  desk.button(true);
  desk.moveOnMac(-230, 0);
  QVERIFY(desk.events.timerPending);
  desk.moveOnMac(60, 0);
  QVERIFY(!desk.events.timerPending);
  QCOMPARE(desk.mac->hints.back(), 0u);
  desk.moveOnMac(-60, 0);
  QVERIFY(desk.events.timerPending);
  desk.button(false);
  QVERIFY(!desk.events.timerPending);
  QCOMPARE(desk.mac->hints.back(), 0u);
  QCOMPARE(desk.events.switches, Switches({kMac}));
  desk.moveOnMac(-1, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::dragWithMissingDisplay_doesNotTransfer()
{
  Desk desk(Layout::Split, {kBuiltIn});
  desk.moveOnWindows(0, 540);
  desk.button(true);
  desk.moveOnMac(20, 0);
  QVERIFY(!desk.events.timerPending);
  QVERIFY(desk.mac->hints.empty());
  desk.button(false);
}

void SplitDisplaySwitchTests::dragWhenLayoutChanges_cancelsTransfer()
{
  Desk desk(Layout::Split);
  desk.moveOnWindows(0, 540);
  desk.button(true);
  desk.moveOnMac(10, 0);
  QVERIFY(desk.events.timerPending);
  desk.reload(Layout::Whole);
  QVERIFY(!desk.events.timerPending);
  desk.button(false);
}

void SplitDisplaySwitchTests::dragWhenDisplayUnplugged_cancelsTransfer()
{
  Desk desk(Layout::Split);
  desk.moveOnWindows(0, 540);
  desk.button(true);
  desk.moveOnMac(20, 0);
  QVERIFY(desk.events.timerPending);
  desk.mac->displays = {kBuiltIn};
  desk.macShapeChanged();
  QVERIFY(!desk.events.timerPending);
  QCOMPARE(desk.mac->hints.back(), 0u);
  desk.button(false);
}

void SplitDisplaySwitchTests::dragWithLockOrRightButton_doesNotTransfer()
{
  Desk desk(Layout::Split);
  desk.moveOnWindows(0, 540);
  desk.button(true, kButtonRight);
  desk.moveOnMac(20, 0);
  QVERIFY(!desk.events.timerPending);
  QVERIFY(desk.mac->hints.empty());
  desk.button(false, kButtonRight);

  desk.button(true);
  desk.moveOnMac(20, 0);
  QVERIFY(desk.events.timerPending);
  Server::LockCursorToComputerInfo lock(Server::LockCursorToComputerInfo::kOn);
  desk.events.dispatchEvent(Event(
      EventTypes::ServerLockCursorToComputer, desk.config.getInputFilter(), static_cast<void *>(&lock),
      Event::EventFlags::DontFreeData
  ));
  QVERIFY(!desk.events.timerPending);
  desk.moveOnMac(20, 0);
  QVERIFY(!desk.events.timerPending);
  QCOMPARE(desk.mac->hints.back(), 0u);
  desk.button(false);
}

void SplitDisplaySwitchTests::dragOutsideSplitLayout_doesNotTransfer()
{
  Desk desk(Layout::ExternalOnly);
  desk.moveOnWindows(1919, 540);
  desk.button(true);
  desk.moveOnMac(-20, 0);
  QVERIFY(!desk.events.timerPending);
  QVERIFY(desk.mac->hints.empty());
  desk.button(false);
}

void SplitDisplaySwitchTests::physicalKeys_followBothMacDisplays()
{
  Desk desk(Layout::Split);
  auto sendKey = [&](KeyButton scan, bool down) {
    const Event event(
        EventTypes::PrimaryComputerPhysicalKey, desk.primary.getEventTarget(),
        new deskflow::keyboard::PhysicalKey(scan, down)
    );
    const bool dispatched = desk.events.dispatchEvent(event);
    Event::deleteData(event);
    QVERIFY(dispatched);
  };
  desk.moveOnWindows(1919, 540);
  sendKey(0x3a, true);
  sendKey(0x04, true);
  sendKey(0x04, false);
  sendKey(0x3a, false);
  desk.moveOnMac(-1, 0);
  sendKey(0x38, true); // A queued event after focus returned to Windows.
  desk.moveOnWindows(0, 540);
  sendKey(0x138, true);
  sendKey(0x138, false);
  const decltype(desk.mac->keys) expected = {{0x3a, true},  {0x04, true},  {0x04, false},
                                             {0x3a, false}, {0x138, true}, {0x138, false}};
  QCOMPARE(desk.mac->keys, expected);
}

void SplitDisplaySwitchTests::delayedSwitch_entersTheDisplayItWaitedFor()
{
  Desk desk(Layout::Split, {kBuiltIn, kExternal}, 250);

  desk.moveOnWindows(1919, 540);
  QVERIFY(desk.events.switches.empty());

  desk.finishSwitchDelay();
  QCOMPARE(desk.events.switches, Switches({kMac}));
  QCOMPARE(desk.mac->enters.back().first, kExternal.x);

  // the left edge of the external display leads back to Windows
  desk.moveOnMac(-1, 0);
  desk.finishSwitchDelay();
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::failedLeave_keepsRoutingFromTheServer()
{
  Desk desk(Layout::Split);

  // Windows refuses to let go of the cursor once, as it can while a
  // secure desktop is up
  desk.windows->canLeaveNow = false;
  desk.moveOnWindows(1919, 540);
  QVERIFY(desk.events.switches.empty());

  desk.windows->canLeaveNow = true;
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.events.switches, Switches({kMac}));
  QCOMPARE(desk.mac->enters.back().first, kBuiltIn.x + kBuiltIn.w - 1);
}

void SplitDisplaySwitchTests::hotkeySwitch_toClientWithoutDisplayList_canLeaveAgain()
{
  // a 1.8 client never reports its displays
  Desk desk(Layout::Split, {});

  desk.hotkeySwitchToMac();
  QCOMPARE(desk.events.switches, Switches({kMac}));

  // the first display cell stands for the whole Mac, and its right edge leads to Windows
  desk.moveOnMac(kMacShape.w, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::hotkeySwitch_savedPositionOffEveryDisplay_entersNearestDisplay()
{
  Desk desk(Layout::Split);

  // below the built-in display, where a display was before it was unplugged
  desk.mac->setJumpCursorPos(100, 1100);
  desk.hotkeySwitchToMac();
  QCOMPARE(desk.events.switches, Switches({kMac}));
  QCOMPARE(desk.mac->enters.back(), Point(100, kBuiltIn.h - 1));

  desk.moveOnMac(kBuiltIn.w - 100, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::hotkeySwitch_cursorOnDisplayWithoutCell_entersDisplayWithCell()
{
  Desk desk(Layout::ExternalOnly);

  // the saved position is on the built-in display, which has no cell
  desk.mac->setJumpCursorPos(100, 100);
  desk.hotkeySwitchToMac();
  QCOMPARE(desk.events.switches, Switches({kMac}));
  QCOMPARE(desk.mac->enters.back(), Point(kExternal.x, 100));

  // the left edge of the external display leads back to Windows
  desk.moveOnMac(-1, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::hotkeySwitch_wholeComputerLayout_entersWholeComputer()
{
  Desk desk(Layout::Whole);

  desk.mac->setJumpCursorPos(100, 100);
  desk.hotkeySwitchToMac();
  QCOMPARE(desk.events.switches, Switches({kMac}));

  // crossing from the built-in display to the external one stays on the Mac
  desk.moveOnMac(2000, 0);
  QCOMPARE(desk.events.switches, Switches({kMac}));

  desk.moveOnMac(kMacShape.w, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::screensaverEnd_onClientWithoutDisplayList_canLeaveAgain()
{
  Desk desk(Layout::Split, {});

  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.events.switches, Switches({kMac}));

  desk.screensaver(true);
  desk.screensaver(false);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows, kMac}));

  // back at the right edge of the first display cell, which leads to Windows
  desk.moveOnMac(1, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows, kMac, kWindows}));
}

void SplitDisplaySwitchTests::activeDisplayUnplugged_routesFromDisplayUnderCursor()
{
  Desk desk(Layout::Split);

  desk.moveOnWindows(1919, 540);
  QCOMPARE(desk.events.switches, Switches({kMac}));

  // the external display is unplugged and macOS moves the cursor onto the built-in one
  desk.mac->displays = {kBuiltIn};
  desk.mac->shape = kBuiltIn;
  desk.mac->cursor = {kBuiltIn.w - 1, 450};
  desk.macShapeChanged();

  // the right edge of the built-in display leads to Windows
  desk.moveOnMac(1, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::reloadWholeToSplit_whileOnMac_canLeaveAgain()
{
  Desk desk(Layout::Whole);

  // the whole Mac is entered at its right edge, on the external display
  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.events.switches, Switches({kMac}));
  QCOMPARE(desk.mac->enters.back().first, kMacShape.x + kMacShape.w - 1);

  desk.reload(Layout::Split);

  // the left edge of the external display now leads to Windows
  desk.moveOnMac(kExternal.x - (kMacShape.x + kMacShape.w), 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

void SplitDisplaySwitchTests::reloadSplitToWhole_whileOnMac_canLeaveAgain()
{
  Desk desk(Layout::Split);

  desk.moveOnWindows(0, 540);
  QCOMPARE(desk.events.switches, Switches({kMac}));
  QCOMPARE(desk.mac->enters.back().first, kBuiltIn.x + kBuiltIn.w - 1);

  desk.reload(Layout::Whole);

  // the cursor crosses onto the external display and stays on the Mac
  desk.moveOnMac(1, 0);
  QCOMPARE(desk.events.switches, Switches({kMac}));
  QCOMPARE(desk.mac->cursor.first, kExternal.x);

  // the right edge of the whole Mac leads to Windows
  desk.moveOnMac(kExternal.w, 0);
  QCOMPARE(desk.events.switches, Switches({kMac, kWindows}));
}

QTEST_MAIN(SplitDisplaySwitchTests)
