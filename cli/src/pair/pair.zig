//! Direct pairing (contracts/pair/pair-contract.md): a host answers the server's routes for the
//! projects it shares, and a guest is the ordinary server client over a tunnel to it. The wire,
//! the codes and the host's store are pure Zig; WebRTC is libdatachannel's C API (`-Dpair`).
pub const config = @import("config.zig");
pub const address = @import("address.zig");
pub const codes = @import("codes/codes.zig");
pub const rtc = @import("link/rtc.zig");
pub const pairing = @import("run/pairing.zig");
pub const exchange = @import("run/exchange.zig");
pub const statusMod = @import("run/status.zig");
pub const focus = @import("guest/focus.zig");
pub const chat = @import("host/chat.zig");
pub const pictures = @import("host/pictures.zig");
pub const guestChat = @import("guest/chat.zig");
pub const hostWrites = @import("host/writes.zig");

pub const Pairing = pairing.Pairing;
pub const Options = @import("link/handshake.zig").Options;
pub const Status = statusMod.Status;
pub const Accepted = @import("run/ops.zig").Accepted;
pub const Joined = @import("run/ops.zig").Joined;
pub const isPairAddress = address.isPairAddress;
pub const isPairHost = address.isPairHost;
pub const acknowledge = statusMod.acknowledge;

test {
    _ = config;
    _ = @import("table.zig");
    _ = address;
    _ = @import("wire/frame.zig");
    _ = @import("wire/reassembler.zig");
    _ = @import("wire/message.zig");
    _ = @import("wire/depth.zig");
    _ = @import("wire/blob.zig");
    _ = codes;
    _ = @import("codes/zlib.zig");
    _ = @import("codes/verify.zig");
    _ = @import("host/store.zig");
    _ = @import("host/record.zig");
    _ = @import("host/charges.zig");
    _ = @import("host/writes.zig");
    _ = @import("host/request.zig");
    _ = @import("host/responder.zig");
    _ = @import("host/files.zig");
    _ = @import("host/host.zig");
    _ = @import("host/chat.zig");
    _ = pictures;
    _ = @import("host/access.zig");
    _ = @import("host/guests.zig");
    _ = @import("link/link.zig");
    _ = @import("link/endpoint.zig");
    _ = @import("link/outbox.zig");
    _ = rtc;
    _ = @import("link/handshake.zig");
    _ = @import("link/ice.zig");
    _ = @import("guest/tunnel.zig");
    _ = focus;
    _ = @import("guest/chat.zig");
    _ = @import("link/inbox.zig");
    _ = pairing;
    _ = @import("run/dispatch.zig");
    _ = @import("run/ops.zig");
    _ = @import("run/access.zig");
    _ = @import("run/chat.zig");
    _ = statusMod;
    _ = exchange;
}
