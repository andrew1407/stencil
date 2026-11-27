//! What the console asks of a host's shared chat (contracts/pair/pair-contract.md §6c), each under
//! the pump's lock: start or stop sharing with a transcript, send one entry, take a guest's message.
//! Twin: `shareChat` / `chatEntry` / `onChatPost` in browser/js/net/pair/controller.js.
const std = @import("std");
const hostChat = @import("../host/chat.zig");
const pairing = @import("pairing.zig");

const Pairing = pairing.Pairing;

/// Shares (`on`) from `entries`, or stops; nothing while this pairing hosts none.
pub fn shareChat(p: *Pairing, on: bool, entries: []const hostChat.Entry) void {
    p.lock();
    defer p.unlock();
    const h = p.host orelse return;
    hostChat.share(h, on, entries) catch {};
}

pub fn chatEntry(p: *Pairing, e: hostChat.Entry) void {
    p.lock();
    defer p.unlock();
    const h = p.host orelse return;
    hostChat.entry(h, e) catch {};
}

/// An answer's pictures, added to its settled entry `id` and sent again.
pub fn chatPictures(p: *Pairing, id: u32, images: []const hostChat.Picture) void {
    p.lock();
    defer p.unlock();
    const h = p.host orelse return;
    hostChat.answerPictures(h, id, images) catch {};
}

/// Whether this host's assistant answers, told to its guests while it shares (§6c `chatStatus`).
pub fn chatStatus(p: *Pairing, ready: bool) void {
    p.lock();
    defer p.unlock();
    if (p.host) |h| hostChat.status(h, ready);
}

/// Whether this pairing's host shares its chat now.
pub fn chatShared(p: *Pairing) bool {
    p.lock();
    defer p.unlock();
    return if (p.host) |h| h.chat.on else false;
}

/// The oldest waiting message of a guest still paired, with the access it has now, owned by `gpa`;
/// null when none is. It waits until `chatPostDone`, so `caps.maxChatPending` counts it.
pub fn takeChatPost(p: *Pairing, gpa: std.mem.Allocator) ?hostChat.Post {
    p.lock();
    defer p.unlock();
    const h = p.host orelse return null;
    std.debug.assert(@import("exchange.zig").sameAllocator(gpa, h.gpa));
    return hostChat.takePost(h);
}

/// Whether guest link `link` is still a welcomed guest of this host: its turn goes on while it is (§6c).
pub fn chatSenderHere(p: *Pairing, link: u32) bool {
    p.lock();
    defer p.unlock();
    const h = p.host orelse return false;
    for (h.guests.items) |g| if (g.ep.link.id == link and g.welcomed and !g.ep.closed and !g.own) return true;
    return false;
}

/// The message last taken was answered or dropped: it waits no more.
pub fn chatPostDone(p: *Pairing) void {
    p.lock();
    defer p.unlock();
    if (p.host) |h| h.chat.answering = false;
}
