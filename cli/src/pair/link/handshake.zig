//! One side of a WebRTC hand-over (contracts/pair/pair-contract.md §2, §8): the offer, which makes
//! the one channel labelled `rtc.channelLabel`, or the answer; the complete SDP once gathering
//! ends (no trickle), then the open channel. Desktop twin: rtc/RtcHandshake.cpp over the C++ API.
const std = @import("std");
const config = @import("../config.zig");
const rtc = @import("rtc.zig");
const ice = @import("ice.zig");
const inboxMod = @import("inbox.zig");

pub const Side = enum { offer, answer };

/// A handshake's link id rides as its user pointer; its top byte routes it to the inbox.
var logger_set = std.atomic.Value(bool).init(false);

fn push(ptr: ?*anyopaque, kind: inboxMod.Kind, dc: i32) void {
    const id: u32 = @intCast(@intFromPtr(ptr));
    const lease = inboxMod.route(id) orelse return;
    defer lease.release();
    lease.inbox.push(.{ .id = id, .kind = kind, .dc = dc });
}

fn onState(_: c_int, state: c_int, ptr: ?*anyopaque) callconv(.c) void {
    if (state == @backingInt(rtc.State.failed) or state == @backingInt(rtc.State.closed)) push(ptr, .failed, -1);
}

fn onGathering(_: c_int, state: c_int, ptr: ?*anyopaque) callconv(.c) void {
    if (state == @backingInt(rtc.Gathering.complete)) push(ptr, .gathered, -1);
}

fn onChannel(_: c_int, dc: c_int, ptr: ?*anyopaque) callconv(.c) void {
    _ = rtc.held(dc);
    var label: [64]u8 = undefined;
    const n = rtc.rtcGetDataChannelLabel(dc, &label, label.len);
    if (n <= 0 or !std.mem.eql(u8, std.mem.sliceTo(label[0..@intCast(n)], 0), config.channel_label)) return rtc.dropChannel(dc);
    watchChannel(dc, ptr);
    push(ptr, .channel, dc);
    if (rtc.rtcIsOpen(dc)) push(ptr, .open, dc);
}

/// The offer side made its one channel itself: any the peer opens is deleted as it arrives, so none
/// waits unread, holding what the peer sends on it.
fn onStray(_: c_int, dc: c_int, _: ?*anyopaque) callconv(.c) void {
    _ = rtc.held(dc);
    rtc.dropChannel(dc);
}

fn onOpen(dc: c_int, ptr: ?*anyopaque) callconv(.c) void {
    push(ptr, .open, dc);
}

fn onClosed(_: c_int, ptr: ?*anyopaque) callconv(.c) void {
    push(ptr, .closed, -1);
}

fn onLow(_: c_int, ptr: ?*anyopaque) callconv(.c) void {
    push(ptr, .drained, -1);
}

fn onMessage(_: c_int, data: ?[*]const u8, size: c_int, ptr: ?*anyopaque) callconv(.c) void {
    const id: u32 = @intCast(@intFromPtr(ptr));
    const lease = inboxMod.route(id) orelse return;
    defer lease.release();
    if (size < 0 or data == null) return lease.inbox.push(.{ .id = id, .kind = .text });
    lease.inbox.pushMessage(id, data.?[0..@intCast(size)], false);
}

fn quiet(_: c_int, _: ?[*:0]const u8) callconv(.c) void {}

fn watchChannel(dc: c_int, ptr: ?*anyopaque) void {
    rtc.rtcSetUserPointer(dc, ptr);
    _ = rtc.rtcSetOpenCallback(dc, onOpen);
    _ = rtc.rtcSetClosedCallback(dc, onClosed);
    _ = rtc.rtcSetMessageCallback(dc, onMessage);
    _ = rtc.rtcSetBufferedAmountLowThreshold(dc, @intCast(config.buffered_low_bytes));
    _ = rtc.rtcSetBufferedAmountLowCallback(dc, onLow);
}

fn zeroed(buf: anytype, s: []const u8) ![*:0]const u8 {
    if (s.len >= buf.len) return error.TooLong;
    @memcpy(buf[0..s.len], s);
    buf[s.len] = 0;
    return @ptrCast(buf);
}

fn dupeZ(gpa: std.mem.Allocator, s: []const u8) ![:0]u8 {
    const z = try gpa.allocSentinel(u8, s.len, 0);
    @memcpy(z[0..s.len], s);
    return z;
}

pub const Options = struct {
    /// "stun:host:port"; empty = no STUN server.
    stun: []const u8 = "",
    /// "turn:host:port" with its login, borrowed from the session's hold; empty `turn` = no relay.
    turn: []const u8 = "",
    turn_username: []const u8 = "",
    turn_password: []const u8 = "",
    /// Gather only relay candidates (`RTC_TRANSPORT_POLICY_RELAY`): the suites' proof the relay carries the link.
    relay_only: bool = false,
    /// One local address to gather on alone (the suites' 127.0.0.1); empty = every interface.
    bind: []const u8 = "",
};

pub const Handshake = struct {
    id: u32,
    side: Side,
    pc: i32 = -1,
    dc: i32 = -1,
    /// The local description once gathered, owned.
    sdp: ?[]u8 = null,
    opened: bool = false,
    failed: bool = false,
    gather_deadline: i64,
    open_deadline: i64,

    /// Starts gathering; the answer side from the host's `offer_sdp`.
    pub fn start(gpa: std.mem.Allocator, id: u32, side: Side, offer_sdp: []const u8, opts: Options, now: i64) !Handshake {
        if (!rtc.enabled) return error.PairingUnavailable;
        if (!logger_set.swap(true, .acq_rel)) rtc.rtcInitLogger(rtc.log_error, quiet);
        var servers: ice.Servers = .{};
        defer servers.zero();
        try servers.build(opts.stun, opts.turn, opts.turn_username, opts.turn_password);
        var bind_z: [64:0]u8 = undefined;
        // The library queues whole messages before any frame cap runs: none may exceed a frame.
        const max_message: c_int = @intCast((config.Caps{}).maxFrameBytes);
        var cfg = rtc.Configuration{ .iceServers = &servers.list, .iceServersCount = @intCast(servers.count), .maxMessageSize = max_message };
        if (opts.relay_only) cfg.iceTransportPolicy = rtc.policy_relay;
        if (opts.bind.len != 0) cfg.bindAddress = try zeroed(&bind_z, opts.bind);
        const t: config.Timing = .{};
        var hs = Handshake{ .id = id, .side = side, .gather_deadline = now + t.gatherTimeoutMs, .open_deadline = now + t.helloTimeoutMs };
        hs.pc = rtc.createPeer(&cfg);
        if (hs.pc < 0) return error.RtcFailed;
        errdefer hs.cancel();
        const ptr: ?*anyopaque = @ptrFromInt(id);
        rtc.rtcSetUserPointer(hs.pc, ptr);
        _ = rtc.rtcSetStateChangeCallback(hs.pc, onState);
        _ = rtc.rtcSetGatheringStateChangeCallback(hs.pc, onGathering);
        if (side == .offer) {
            hs.dc = rtc.createChannel(hs.pc, config.channel_label);
            if (hs.dc < 0) return error.RtcFailed;
            watchChannel(hs.dc, ptr);
            _ = rtc.rtcSetDataChannelCallback(hs.pc, onStray);
            return hs;
        }
        _ = rtc.rtcSetDataChannelCallback(hs.pc, onChannel);
        const sdp_z = try dupeZ(gpa, offer_sdp);
        defer gpa.free(sdp_z);
        if (rtc.rtcSetRemoteDescription(hs.pc, sdp_z, "offer") < 0) return error.BadOffer;
        return hs;
    }

    /// The offer side, once the guest's answer has decoded.
    pub fn applyAnswer(self: *Handshake, gpa: std.mem.Allocator, answer_sdp: []const u8) !void {
        if (!rtc.enabled) return error.PairingUnavailable;
        const z = try dupeZ(gpa, answer_sdp);
        defer gpa.free(z);
        if (self.pc < 0 or rtc.rtcSetRemoteDescription(self.pc, z, "answer") < 0) return error.BadAnswer;
    }

    /// The local description as it stands, once gathering ended or its time ran out.
    pub fn gathered(self: *Handshake, gpa: std.mem.Allocator) void {
        if (self.sdp != null or self.pc < 0) return;
        self.sdp = rtc.localDescription(gpa, self.pc);
        if (self.sdp == null) self.failed = true;
    }

    pub fn cancel(self: *Handshake) void {
        rtc.destroy(self.pc, self.dc);
        self.pc = -1;
        self.dc = -1;
    }

    pub fn deinit(self: *Handshake, gpa: std.mem.Allocator) void {
        self.cancel();
        if (self.sdp) |s| gpa.free(s);
        self.sdp = null;
    }
};
