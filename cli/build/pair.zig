//! The `-Dpair` build: libdatachannel v0.24.8 (data channels only, no media, no WebSocket), the
//! libjuice, usrsctp and plog commits it pins as submodules, and mbedTLS 3.6 for its DTLS, each a
//! static library of pinned sources (build.zig.zon). Desktop twin: desktop/cmake/StencilPairRadios.cmake.
const std = @import("std");

/// On for every target the console runs on; Windows has no console, so nothing there would
/// reach a link (`-Dpair=true` still builds it). `-Dpair=false` builds without it anywhere.
pub fn default(t: std.Target) bool {
    return t.os.tag != .windows;
}

pub const Libs = struct { libs: [4]*std.Build.Step.Compile, windows: bool };

const usrsctp_sources = [_][]const u8{ "netinet/sctp_asconf.c", "netinet/sctp_auth.c", "netinet/sctp_bsd_addr.c", "netinet/sctp_callout.c", "netinet/sctp_cc_functions.c", "netinet/sctp_crc32.c", "netinet/sctp_indata.c", "netinet/sctp_input.c", "netinet/sctp_output.c", "netinet/sctp_pcb.c", "netinet/sctp_peeloff.c", "netinet/sctp_sha1.c", "netinet/sctp_ss_functions.c", "netinet/sctp_sysctl.c", "netinet/sctp_timer.c", "netinet/sctp_userspace.c", "netinet/sctp_usrreq.c", "netinet/sctputil.c", "netinet6/sctp6_usrreq.c", "user_environment.c", "user_mbuf.c", "user_recv_thread.c", "user_socket.c" };

const juice_sources = [_][]const u8{ "addr.c", "agent.c", "crc32.c", "const_time.c", "conn.c", "conn_poll.c", "conn_thread.c", "conn_mux.c", "base64.c", "hash.c", "hmac.c", "ice.c", "juice.c", "log.c", "random.c", "server.c", "stun.c", "timestamp.c", "tcp.c", "turn.c", "udp.c" };

const datachannel_sources = [_][]const u8{ "candidate.cpp", "channel.cpp", "configuration.cpp", "datachannel.cpp", "dependencydescriptor.cpp", "description.cpp", "iceudpmuxlistener.cpp", "mediahandler.cpp", "global.cpp", "message.cpp", "peerconnection.cpp", "rtcpreceivingsession.cpp", "track.cpp", "websocket.cpp", "websocketserver.cpp", "rtppacketizationconfig.cpp", "rtcpsrreporter.cpp", "rtppacketizer.cpp", "rtpdepacketizer.cpp", "h264rtppacketizer.cpp", "h264rtpdepacketizer.cpp", "nalunit.cpp", "h265rtppacketizer.cpp", "h265rtpdepacketizer.cpp", "h265nalunit.cpp", "av1rtppacketizer.cpp", "rtcpnackresponder.cpp", "rtp.cpp", "capi.cpp", "plihandler.cpp", "pacinghandler.cpp", "rembhandler.cpp", "impl/certificate.cpp", "impl/channel.cpp", "impl/datachannel.cpp", "impl/dtlssrtptransport.cpp", "impl/dtlstransport.cpp", "impl/icetransport.cpp", "impl/iceudpmuxlistener.cpp", "impl/init.cpp", "impl/peerconnection.cpp", "impl/logcounter.cpp", "impl/sctptransport.cpp", "impl/threadpool.cpp", "impl/tls.cpp", "impl/track.cpp", "impl/utils.cpp", "impl/processor.cpp", "impl/sha.cpp", "impl/pollinterrupter.cpp", "impl/pollservice.cpp", "impl/http.cpp", "impl/httpproxytransport.cpp", "impl/tcpserver.cpp", "impl/tcptransport.cpp", "impl/tlstransport.cpp", "impl/transport.cpp", "impl/verifiedtlstransport.cpp", "impl/websocket.cpp", "impl/websocketserver.cpp", "impl/wstransport.cpp", "impl/wshandshake.cpp" };

const mbedtls_sources = [_][]const u8{ "aes.c", "aesni.c", "aesce.c", "aria.c", "asn1parse.c", "asn1write.c", "base64.c", "bignum.c", "bignum_core.c", "bignum_mod.c", "bignum_mod_raw.c", "block_cipher.c", "camellia.c", "ccm.c", "chacha20.c", "chachapoly.c", "cipher.c", "cipher_wrap.c", "constant_time.c", "cmac.c", "ctr_drbg.c", "des.c", "dhm.c", "ecdh.c", "ecdsa.c", "ecjpake.c", "ecp.c", "ecp_curves.c", "entropy.c", "entropy_poll.c", "error.c", "gcm.c", "hkdf.c", "hmac_drbg.c", "lmots.c", "lms.c", "md.c", "md5.c", "memory_buffer_alloc.c", "nist_kw.c", "oid.c", "padlock.c", "pem.c", "pk.c", "pk_ecc.c", "pk_wrap.c", "pkcs12.c", "pkcs5.c", "pkparse.c", "pkwrite.c", "platform.c", "platform_util.c", "poly1305.c", "psa_crypto.c", "psa_crypto_aead.c", "psa_crypto_cipher.c", "psa_crypto_client.c", "psa_crypto_driver_wrappers_no_static.c", "psa_crypto_ecp.c", "psa_crypto_ffdh.c", "psa_crypto_hash.c", "psa_crypto_mac.c", "psa_crypto_pake.c", "psa_crypto_rsa.c", "psa_crypto_se.c", "psa_crypto_random.c", "psa_crypto_slot_management.c", "psa_crypto_storage.c", "psa_its_file.c", "psa_util.c", "ripemd160.c", "rsa.c", "rsa_alt_helpers.c", "sha1.c", "sha256.c", "sha512.c", "sha3.c", "threading.c", "timing.c", "version.c", "version_features.c", "pkcs7.c", "x509.c", "x509_create.c", "x509_crl.c", "x509_crt.c", "x509_csr.c", "x509write.c", "x509write_crt.c", "x509write_csr.c", "debug.c", "mps_reader.c", "mps_trace.c", "net_sockets.c", "ssl_cache.c", "ssl_ciphersuites.c", "ssl_client.c", "ssl_cookie.c", "ssl_debug_helpers_generated.c", "ssl_msg.c", "ssl_ticket.c", "ssl_tls.c", "ssl_tls12_client.c", "ssl_tls12_server.c", "ssl_tls13_keys.c", "ssl_tls13_server.c", "ssl_tls13_client.c", "ssl_tls13_generic.c" };

/// Defines every unit that includes mbedTLS's headers must share, so its struct layouts agree:
/// libdatachannel's DTLS names the SRTP profiles whether or not media is built.
fn mbedFlags(windows: bool) []const []const u8 {
    return if (windows) &.{"-DMBEDTLS_SSL_DTLS_SRTP"} else &.{ "-DMBEDTLS_SSL_DTLS_SRTP", "-DMBEDTLS_THREADING_C", "-DMBEDTLS_THREADING_PTHREAD" };
}

/// usrsctp's platform probes (its CMakeLists' check_include_files), by target; on macOS only what
/// Zig's own libc headers hold, so a cross build from Linux probes as a native one does.
fn sctpFlags(b: *std.Build, t: std.Target) []const []const u8 {
    const base = [_][]const u8{ "-w", "-std=c99", "-D__Userspace__", "-DSCTP_SIMPLE_ALLOCATOR", "-DSCTP_PROCESS_LEVEL_LOCKS", "-DHAVE_STDATOMIC_H" };
    const extra: []const []const u8 = switch (t.os.tag) {
        .linux => &.{ "-D_GNU_SOURCE", "-DHAVE_LINUX_IF_ADDR_H", "-DHAVE_LINUX_RTNETLINK_H", "-DHAVE_NETINET_IP_ICMP_H", "-DHAVE_NET_ROUTE_H" },
        .macos => &.{ "-D__APPLE_USE_RFC_2292", "-DHAVE_SYS_QUEUE_H", "-DHAVE_SA_LEN", "-DHAVE_SIN_LEN", "-DHAVE_SIN6_LEN", "-DHAVE_SCONN_LEN" },
        .windows => &.{ "-DSCTP_STDINT_INCLUDE=<stdint.h>", "-DWIN32_LEAN_AND_MEAN" },
        else => &.{},
    };
    return std.mem.concat(b.allocator, []const u8, &.{ &base, extra }) catch @panic("OOM");
}

fn library(b: *std.Build, name: []const u8, target: std.Build.ResolvedTarget, cpp: bool) *std.Build.Step.Compile {
    // Vendored C/C++ at -O2 whatever the CLI's mode, sanitizers off: their code, not ours.
    const mod = b.createModule(.{ .target = target, .optimize = .ReleaseFast, .link_libc = true, .link_libcpp = cpp, .sanitize_c = .off });
    return b.addLibrary(.{ .name = name, .root_module = mod, .linkage = .static });
}

/// The four libraries, or null while their sources are still being fetched.
pub fn libraries(b: *std.Build, target: std.Build.ResolvedTarget) ?Libs {
    const dc = b.lazyDependency("libdatachannel", .{}) orelse return null;
    const juice = b.lazyDependency("libjuice", .{}) orelse return null;
    const sctp = b.lazyDependency("usrsctp", .{}) orelse return null;
    const plog = b.lazyDependency("plog", .{}) orelse return null;
    const mbed = b.lazyDependency("mbedtls", .{}) orelse return null;
    const t = target.result;
    const windows = t.os.tag == .windows;
    const a = b.allocator;

    const mbedtls = library(b, "stencil-mbedtls", target, false);
    mbedtls.root_module.addIncludePath(mbed.path("include"));
    mbedtls.root_module.addIncludePath(mbed.path("library"));
    mbedtls.root_module.addCSourceFiles(.{ .root = mbed.path("library"), .files = &mbedtls_sources, .flags = std.mem.concat(a, []const u8, &.{ &.{ "-w", "-std=c99" }, mbedFlags(windows) }) catch @panic("OOM") });

    const usrsctp = library(b, "stencil-usrsctp", target, false);
    usrsctp.root_module.addIncludePath(sctp.path("usrsctplib"));
    usrsctp.root_module.addCSourceFiles(.{ .root = sctp.path("usrsctplib"), .files = &usrsctp_sources, .flags = sctpFlags(b, t) });

    const libjuice = library(b, "stencil-juice", target, false);
    for ([_][]const u8{ "include", "include/juice", "src" }) |dir| libjuice.root_module.addIncludePath(juice.path(dir));
    const juice_flags: []const []const u8 = if (windows) &.{ "-w", "-std=gnu11", "-DJUICE_STATIC", "-DJUICE_EXPORTS", "-DUSE_NETTLE=0", "-DWIN32_LEAN_AND_MEAN" } else &.{ "-w", "-std=gnu11", "-DJUICE_STATIC", "-DJUICE_EXPORTS", "-DUSE_NETTLE=0" };
    libjuice.root_module.addCSourceFiles(.{ .root = juice.path("src"), .files = &juice_sources, .flags = juice_flags });

    const datachannel = library(b, "stencil-datachannel", target, true);
    const m = datachannel.root_module;
    for ([_][]const u8{ "include", "include/rtc", "src" }) |dir| m.addIncludePath(dc.path(dir));
    m.addIncludePath(juice.path("include"));
    m.addIncludePath(sctp.path("usrsctplib"));
    m.addIncludePath(plog.path("include"));
    m.addIncludePath(mbed.path("include"));
    const dc_base = [_][]const u8{ "-w", "-std=c++17", "-DRTC_STATIC", "-DRTC_EXPORTS", "-DRTC_ENABLE_WEBSOCKET=0", "-DRTC_ENABLE_MEDIA=0", "-DUSE_MBEDTLS=1", "-DUSE_GNUTLS=0", "-DUSE_NICE=0", "-DRTC_SYSTEM_JUICE=0", "-DJUICE_STATIC" };
    // usrsctp.h gives a BSD's sockaddr_conn its length byte, so both sides must set it.
    const dc_os: []const []const u8 = if (windows) &.{ "-DWIN32_LEAN_AND_MEAN", "-DSCTP_STDINT_INCLUDE=<stdint.h>" } else if (t.os.tag == .macos) &.{"-DHAVE_SCONN_LEN"} else &.{};
    m.addCSourceFiles(.{ .root = dc.path("src"), .files = &datachannel_sources, .flags = std.mem.concat(a, []const u8, &.{ &dc_base, dc_os, mbedFlags(windows) }) catch @panic("OOM") });
    return .{ .libs = .{ datachannel, libjuice, usrsctp, mbedtls }, .windows = windows };
}

/// Links the libraries into `mod`, and the system libraries they call on Windows.
pub fn link(mod: *std.Build.Module, libs: Libs) void {
    for (libs.libs) |l| mod.linkLibrary(l);
    if (libs.windows) for ([_][]const u8{ "ws2_32", "iphlpapi", "bcrypt" }) |s| mod.linkSystemLibrary(s, .{});
}
