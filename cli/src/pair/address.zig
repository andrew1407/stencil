//! The pair address (contracts/pair/pair-contract.md §7): `https://<linkId>.pair.invalid`, which no
//! resolver answers. `isPairAddress` keeps it out of saved servers, share links, the assistant and
//! the fetch guard's judgement. Browser twin: browser/js/core/connection/urlRules.js; corpus addresses.json.
const std = @import("std");
const config = @import("config.zig");

pub fn validLinkId(id: []const u8) bool {
    if (id.len < config.link_id_min or id.len > config.link_id_max) return false;
    for (id) |c| if (!(std.ascii.isLower(c) or std.ascii.isDigit(c))) return false;
    return true;
}

/// Room for the longest pair address.
pub const Buf = [config.address_scheme.len + 3 + config.link_id_max + config.address_suffix.len]u8;

/// The address a link id names, or null for an id outside `address.linkIdPattern`.
pub fn pairAddress(buf: *Buf, link_id: []const u8) ?[]const u8 {
    if (!validLinkId(link_id)) return null;
    return std.fmt.bufPrint(buf, "{s}://{s}{s}", .{ config.address_scheme, link_id, config.address_suffix }) catch null;
}

/// Whether a bare host (no port) is one valid link id followed by the suffix, case-insensitively.
pub fn isPairHost(host: []const u8) bool {
    if (host.len <= config.address_suffix.len) return false;
    const cut = host.len - config.address_suffix.len;
    if (!std.ascii.eqlIgnoreCase(host[cut..], config.address_suffix)) return false;
    var lower: [config.link_id_max]u8 = undefined;
    const label = host[0..cut];
    if (label.len > lower.len) return false;
    return validLinkId(std.ascii.lowerString(lower[0..label.len], label));
}

/// The host of an `https` URL as written — no login, port or path — or null when it is no such URL.
fn hostOf(url: []const u8) ?[]const u8 {
    const scheme = config.address_scheme ++ "://";
    if (url.len < scheme.len or !std.ascii.eqlIgnoreCase(url[0..scheme.len], scheme)) return null;
    const rest = url[scheme.len..];
    var authority = rest[0 .. std.mem.indexOfAny(u8, rest, "/?#") orelse rest.len];
    if (std.mem.lastIndexOfScalar(u8, authority, '@')) |at| authority = authority[at + 1 ..];
    if (std.mem.lastIndexOfScalar(u8, authority, ':')) |colon| {
        for (authority[colon + 1 ..]) |c| if (!std.ascii.isDigit(c)) return null;
        authority = authority[0..colon];
    }
    return authority;
}

/// Whether `url` is an `https` URL whose host is a pair host; a login, a port or a path does not matter.
pub fn isPairAddress(url: []const u8) bool {
    return isPairHost(hostOf(url) orelse return false);
}

/// The origin of a pair URL as the host minted it (lower-case, no login, port or path), into `buf`.
pub fn originOf(buf: *Buf, url: []const u8) ?[]const u8 {
    const host = hostOf(url) orelse return null;
    if (!isPairHost(host)) return null;
    const id = host[0 .. host.len - config.address_suffix.len];
    var lower: [config.link_id_max]u8 = undefined;
    return pairAddress(buf, std.ascii.lowerString(lower[0..id.len], id));
}

const testing = std.testing;

test "a pair address names one valid link id under the suffix" {
    var buf: Buf = undefined;
    try testing.expectEqualStrings("https://abcd1234.pair.invalid", pairAddress(&buf, "abcd1234").?);
    try testing.expect(pairAddress(&buf, "abc") == null);
    try testing.expect(isPairAddress("HTTPS://ABCD1234.PAIR.INVALID/projects"));
    try testing.expect(isPairAddress("https://user@abcd1234.pair.invalid"));
    try testing.expect(!isPairAddress("https://abcd1234.pair.invalid@example.com"));
    try testing.expectEqualStrings("https://abcd1234.pair.invalid", originOf(&buf, "https://ABCD1234.pair.invalid:8443/x").?);
    try testing.expectEqualStrings("https://abcd1234.pair.invalid", originOf(&buf, "https://user:pw@abcd1234.pair.invalid/x").?);
    try testing.expect(originOf(&buf, "https://abcd1234.pair.invalid@example.com/x") == null);
}
