//! The slice of libdatachannel's C API (its rtc.h, v0.24.8) a pairing drives, hand-written as
//! core/cApi.zig is. Built only with `-Dpair`; without it `enabled` is false and no symbol is
//! referenced. Desktop twin over the C++ API: desktop/src/net/pair/rtc/RtcLink.cpp.
const std = @import("std");
const build_options = @import("build_options");

pub const enabled = build_options.pair;

pub const State = enum(c_int) { new = 0, connecting = 1, connected = 2, disconnected = 3, failed = 4, closed = 5 };
pub const Gathering = enum(c_int) { new = 0, in_progress = 1, complete = 2 };
pub const log_error: c_int = 2;
/// `rtcTransportPolicy`: RTC_TRANSPORT_POLICY_RELAY.
pub const policy_relay: c_int = 1;

pub const Configuration = extern struct {
    iceServers: ?[*]const ?[*:0]const u8 = null,
    iceServersCount: c_int = 0,
    proxyServer: ?[*:0]const u8 = null,
    bindAddress: ?[*:0]const u8 = null,
    certificateType: c_int = 0,
    iceTransportPolicy: c_int = 0,
    enableIceTcp: bool = false,
    enableIceUdpMux: bool = false,
    disableAutoNegotiation: bool = false,
    forceMediaTransport: bool = false,
    portRangeBegin: u16 = 0,
    portRangeEnd: u16 = 0,
    mtu: c_int = 0,
    maxMessageSize: c_int = 0,
};

pub const LogFn = *const fn (level: c_int, message: ?[*:0]const u8) callconv(.c) void;
pub const StateFn = *const fn (pc: c_int, state: c_int, ptr: ?*anyopaque) callconv(.c) void;
pub const ChannelFn = *const fn (pc: c_int, dc: c_int, ptr: ?*anyopaque) callconv(.c) void;
pub const IdFn = *const fn (id: c_int, ptr: ?*anyopaque) callconv(.c) void;
pub const MessageFn = *const fn (id: c_int, message: ?[*]const u8, size: c_int, ptr: ?*anyopaque) callconv(.c) void;

pub extern fn rtcInitLogger(level: c_int, cb: ?LogFn) void;
pub extern fn rtcSetUserPointer(id: c_int, ptr: ?*anyopaque) void;
pub extern fn rtcCreatePeerConnection(config: *const Configuration) c_int;
pub extern fn rtcDeletePeerConnection(pc: c_int) c_int;
pub extern fn rtcSetStateChangeCallback(pc: c_int, cb: ?StateFn) c_int;
pub extern fn rtcSetGatheringStateChangeCallback(pc: c_int, cb: ?StateFn) c_int;
pub extern fn rtcSetDataChannelCallback(pc: c_int, cb: ?ChannelFn) c_int;
pub extern fn rtcSetRemoteDescription(pc: c_int, sdp: [*:0]const u8, kind: ?[*:0]const u8) c_int;
pub extern fn rtcGetLocalDescription(pc: c_int, buffer: ?[*]u8, size: c_int) c_int;
pub extern fn rtcCreateDataChannel(pc: c_int, label: [*:0]const u8) c_int;
pub extern fn rtcGetDataChannelLabel(dc: c_int, buffer: ?[*]u8, size: c_int) c_int;
pub extern fn rtcDeleteDataChannel(dc: c_int) c_int;
pub extern fn rtcSetOpenCallback(id: c_int, cb: ?IdFn) c_int;
pub extern fn rtcSetClosedCallback(id: c_int, cb: ?IdFn) c_int;
pub extern fn rtcSetMessageCallback(id: c_int, cb: ?MessageFn) c_int;
pub extern fn rtcSetBufferedAmountLowCallback(id: c_int, cb: ?IdFn) c_int;
pub extern fn rtcSetBufferedAmountLowThreshold(id: c_int, amount: c_int) c_int;
pub extern fn rtcSendMessage(id: c_int, data: [*]const u8, size: c_int) c_int;
pub extern fn rtcGetBufferedAmount(id: c_int) c_int;
pub extern fn rtcIsOpen(id: c_int) bool;

/// Connections and channels this process holds, so a test counts them back to where they were.
pub var live: std.atomic.Value(i32) = .init(0);

pub fn createPeer(cfg: *const Configuration) c_int {
    return held(rtcCreatePeerConnection(cfg));
}

pub fn createChannel(pc: c_int, label: [*:0]const u8) c_int {
    return held(rtcCreateDataChannel(pc, label));
}

/// One more held when `id` names one; a channel a peer opened is held from its callback on.
pub fn held(id: c_int) c_int {
    if (id >= 0) _ = live.fetchAdd(1, .monotonic);
    return id;
}

fn release(rc: c_int) void {
    if (rc >= 0) _ = live.fetchSub(1, .monotonic);
}

/// Sends one binary message; false when the channel refused it.
pub fn send(dc: i32, bytes: []const u8) bool {
    if (!enabled or dc < 0) return false;
    return rtcSendMessage(dc, bytes.ptr, @intCast(bytes.len)) >= 0;
}

pub fn buffered(dc: i32) usize {
    if (!enabled or dc < 0) return 0;
    const n = rtcGetBufferedAmount(dc);
    return if (n < 0) 0 else @intCast(n);
}

/// The channel, then its connection, deleted: no callback of either runs after this returns.
pub fn destroy(pc: i32, dc: i32) void {
    if (!enabled) return;
    if (dc >= 0) release(rtcDeleteDataChannel(dc));
    if (pc >= 0) release(rtcDeletePeerConnection(pc));
}

/// A channel no link adopts, deleted. Its callbacks go first: a delete closes the channel, and a
/// close heard under the link's id would end the link.
pub fn dropChannel(dc: i32) void {
    if (!enabled or dc < 0) return;
    _ = rtcSetClosedCallback(dc, null);
    _ = rtcSetMessageCallback(dc, null);
    _ = rtcSetOpenCallback(dc, null);
    release(rtcDeleteDataChannel(dc));
}

/// The local description once gathering completed, owned; null when there is none.
pub fn localDescription(gpa: std.mem.Allocator, pc: i32) ?[]u8 {
    if (!enabled) return null;
    const n = rtcGetLocalDescription(pc, null, 0);
    if (n <= 1) return null;
    const buf = gpa.alloc(u8, @intCast(n)) catch return null;
    defer gpa.free(buf);
    if (rtcGetLocalDescription(pc, buf.ptr, n) < 0) return null;
    const len = std.mem.indexOfScalar(u8, buf, 0) orelse buf.len;
    return gpa.dupe(u8, buf[0..len]) catch null;
}
