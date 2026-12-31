// Host-Unit-Tests fuer die reinen Firmware-Module (Etappe 3a).
// Anonymisierte Protokoll-Vektoren, aufgebaut nach docs/PROTOCOL.md und
// docs/SLIMPROTO_PLAYBACK_SEQUENCE.md (Messwerte Versuche 2-5), keine
// echten MACs/IPs/UUIDs. Ausfuehren: firmware/test/run_host_tests.ps1
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "CometdProtocol.h"
#include "DiscoveryProtocol.h"
#include "HttpChunkedDecoder.h"
#include "IcyMetadata.h"
#include "PlaybackController.h"
#include "RingBuffer.h"
#include "PlayerSession.h"
#include "ScpiCommands.h"
#include "RadioBrowserMenu.h"
#include "RadioPresets.h"
#include "FavoriteMenu.h"
#include "StreamProgress.h"
#include "StationStore.h"
#include "SlimProtoParser.h"
#include "StreamResolver.h"
#include "StreamUrl.h"
#include "WebPage.h"
#include "WebResponse.h"

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        ++g_checks;                                                       \
        if (!(cond)) {                                                    \
            ++g_failures;                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
        }                                                                 \
    } while (0)

#define CHECK_STREQ(a, b)                                                 \
    do {                                                                  \
        ++g_checks;                                                       \
        if (std::strcmp((a), (b)) != 0) {                                 \
            ++g_failures;                                                 \
            std::printf("FAIL %s:%d: '%s' != '%s'\n", __FILE__, __LINE__, \
                        (a), (b));                                        \
        }                                                                 \
    } while (0)

namespace {

std::vector<uint8_t> clientFrame(const char opcode[4],
                                 const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> out;
    const uint32_t len = static_cast<uint32_t>(payload.size());
    out.insert(out.end(), opcode, opcode + 4);
    out.push_back(static_cast<uint8_t>(len >> 24));
    out.push_back(static_cast<uint8_t>(len >> 16));
    out.push_back(static_cast<uint8_t>(len >> 8));
    out.push_back(static_cast<uint8_t>(len));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

void appendTag(std::vector<uint8_t>& buf, const char* tag,
               const std::vector<uint8_t>& value) {
    buf.insert(buf.end(), tag, tag + 4);
    buf.push_back(static_cast<uint8_t>(value.size()));
    buf.insert(buf.end(), value.begin(), value.end());
}

std::vector<uint8_t> statPayload(const char* event, size_t len = 51) {
    std::vector<uint8_t> p(len, 0);
    if (len >= 4) std::memcpy(p.data(), event, 4);
    return p;
}

std::vector<uint8_t> heloPayloadWithUuid() {
    std::vector<uint8_t> p;
    p.push_back(9);  // device id (Radio gemessen)
    p.push_back(0);  // revision
    const uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    p.insert(p.end(), mac, mac + 6);
    for (uint8_t i = 0; i < 16; ++i) p.push_back(i);             // uuid
    p.push_back(0x40); p.push_back(0x00);                        // wlan 0x4000
    p.insert(p.end(), {0, 0, 0, 0});                             // bytes H
    p.insert(p.end(), {0, 0, 0, 123});                           // bytes L
    p.push_back('D'); p.push_back('E');                          // sprache
    const char* caps =
        "Model=baby,Firmware=7.7.3-r16676,mp3,aac,ogg,flc,wma";
    p.insert(p.end(), caps, caps + std::strlen(caps));
    return p;
}

void testDiscovery() {
    const char* kUuid = "00112233-4455-6677-8899-aabbccddeeff";
    // Anfrage wie gemessen (PROTOCOL §8.3): e + IPAD/NAME/JSON/VERS/UUID/JVID
    std::vector<uint8_t> req;
    req.push_back('e');
    appendTag(req, "IPAD", {0, 0, 0, 0});
    appendTag(req, "NAME", {});
    appendTag(req, "JSON", {});
    appendTag(req, "VERS", {});
    appendTag(req, "UUID", {});
    appendTag(req, "JVID", {});

    discovery::RequestInfo info;
    CHECK(discovery::parseDiscoveryRequest(req.data(), req.size(), info));
    CHECK(info.valid);
    CHECK(!info.malformed);
    CHECK(info.tagCount == 6);

    uint8_t resp[512];
    const size_t n = discovery::buildDiscoveryResponse(
        info, "ESP32 Radio Server", "9000", "7.999.999", kUuid, resp,
        sizeof(resp));
    std::string expected = "E";
    expected += "NAME";
    expected.push_back(static_cast<char>(18));
    expected += "ESP32 Radio Server";
    expected += "JSON";
    expected.push_back(4);
    expected += "9000";
    expected += "VERS";
    expected.push_back(9);
    expected += "7.999.999";
    expected += "UUID";
    expected.push_back(36);
    expected += kUuid;
    CHECK(n == expected.size());
    CHECK(n == expected.size() &&
          std::memcmp(resp, expected.data(), n) == 0);

    // Nur JVID angefragt -> Standardsatz, beginnt mit NAME.
    std::vector<uint8_t> req2 = {'e'};
    appendTag(req2, "JVID", {});
    discovery::RequestInfo info2;
    CHECK(discovery::parseDiscoveryRequest(req2.data(), req2.size(), info2));
    const size_t n2 = discovery::buildDiscoveryResponse(
        info2, "ESP32 Radio Server", "9000", "7.999.999", kUuid, resp,
        sizeof(resp));
    CHECK(n2 > 5 && std::memcmp(resp, "ENAME", 5) == 0);

    // Reihenfolge wird gespiegelt: UUID vor NAME.
    std::vector<uint8_t> req3 = {'e'};
    appendTag(req3, "UUID", {});
    appendTag(req3, "NAME", {});
    discovery::RequestInfo info3;
    CHECK(discovery::parseDiscoveryRequest(req3.data(), req3.size(), info3));
    const size_t n3 = discovery::buildDiscoveryResponse(
        info3, "ESP32 Radio Server", "9000", "7.999.999", kUuid, resp,
        sizeof(resp));
    CHECK(n3 > 5 && std::memcmp(resp, "EUUID", 5) == 0);

    // Nur 'e' (1 Byte): gueltig, Standardsatz.
    discovery::RequestInfo info4;
    const uint8_t onlyE = 'e';
    CHECK(discovery::parseDiscoveryRequest(&onlyE, 1, info4));
    CHECK(info4.tagCount == 0 && !info4.malformed);

    // Abgeschnittener TLV -> malformed, kein Crash, Antwort trotzdem moeglich.
    std::vector<uint8_t> bad = {'e'};
    const char* nm = "NAME";
    bad.insert(bad.end(), nm, nm + 4);
    bad.push_back(10);
    bad.push_back('x');
    bad.push_back('y');
    discovery::RequestInfo info5;
    CHECK(discovery::parseDiscoveryRequest(bad.data(), bad.size(), info5));
    CHECK(info5.malformed);
    CHECK(info5.tagCount == 0);
    const size_t n5 = discovery::buildDiscoveryResponse(
        info5, "ESP32 Radio Server", "9000", "7.999.999", kUuid, resp,
        sizeof(resp));
    CHECK(n5 > 5 && resp[0] == 'E');

    // Falsches erstes Byte / leer / nullptr.
    discovery::RequestInfo info6;
    const uint8_t wrong = 'x';
    CHECK(!discovery::parseDiscoveryRequest(&wrong, 1, info6));
    CHECK(!info6.valid);
    CHECK(!discovery::parseDiscoveryRequest(nullptr, 0, info6));

    // Zu kleiner Puffer -> 0.
    uint8_t tiny[2];
    CHECK(discovery::buildDiscoveryResponse(info, "ESP32 Radio Server", "9000",
                                            "7.999.999", kUuid, tiny,
                                            sizeof(tiny)) == 0);

    // UUID-Format: Laenge 36, Striche an 8/13/18/23, deterministisch.
    char uuidOut[37];
    const uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    discovery::formatServerUuid(mac, uuidOut);
    CHECK(std::strlen(uuidOut) == 36);
    CHECK(uuidOut[8] == '-' && uuidOut[13] == '-' && uuidOut[18] == '-' &&
          uuidOut[23] == '-');
    char uuidOut2[37];
    discovery::formatServerUuid(mac, uuidOut2);
    CHECK_STREQ(uuidOut, uuidOut2);
    const uint8_t mac2[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02};
    char uuidOut3[37];
    discovery::formatServerUuid(mac2, uuidOut3);
    CHECK(std::strcmp(uuidOut, uuidOut3) != 0);
}

void testParserFraming() {
    // Ganzes Frame in einem Chunk.
    {
        slimproto::Parser parser;
        const auto frame = clientFrame("STAT", statPayload("STMt"));
        CHECK(parser.feed(frame.data(), frame.size()));
        slimproto::Frame out;
        CHECK(parser.next(out));
        CHECK(std::memcmp(out.opcode, "STAT", 4) == 0);
        CHECK(out.payloadLen == 51);
        CHECK(std::memcmp(out.payload, "STMt", 4) == 0);
        CHECK(!parser.next(out));
    }
    // Byte fuer Byte fragmentiert.
    {
        slimproto::Parser parser;
        const auto frame = clientFrame("HELO", heloPayloadWithUuid());
        slimproto::Frame out;
        bool got = false;
        for (size_t i = 0; i < frame.size(); ++i) {
            CHECK(parser.feed(&frame[i], 1));
            got = parser.next(out);
            CHECK(i + 1 == frame.size() ? got : !got);
        }
        CHECK(got && out.payloadLen == heloPayloadWithUuid().size());
    }
    // Zwei Frames in einem Chunk.
    {
        slimproto::Parser parser;
        auto a = clientFrame("SETD", {0, 'A'});
        auto b = clientFrame("STAT", statPayload("STMs", 51));
        a.insert(a.end(), b.begin(), b.end());
        CHECK(parser.feed(a.data(), a.size()));
        slimproto::Frame out;
        CHECK(parser.next(out) && std::memcmp(out.opcode, "SETD", 4) == 0);
        CHECK(out.payloadLen == 2);
        CHECK(parser.next(out) && std::memcmp(out.opcode, "STAT", 4) == 0);
        CHECK(!parser.next(out));
    }
    // Kopf gesplittet (3 + Rest).
    {
        slimproto::Parser parser;
        const auto frame = clientFrame("DSCO", {4});
        CHECK(parser.feed(frame.data(), 3));
        slimproto::Frame out;
        CHECK(!parser.next(out));
        CHECK(parser.feed(frame.data() + 3, frame.size() - 3));
        CHECK(parser.next(out) && out.payloadLen == 1 && out.payload[0] == 4);
    }
    // Ungueltige Laenge 0xFFFFFFFF -> Fehler, kein Crash.
    {
        slimproto::Parser parser;
        const uint8_t hdr[8] = {'S', 'T', 'A', 'T', 0xFF, 0xFF, 0xFF, 0xFF};
        CHECK(!parser.feed(hdr, sizeof(hdr)));
        CHECK(parser.error());
        slimproto::Frame out;
        CHECK(!parser.next(out));
        // Reset stellt wieder her.
        parser.reset();
        CHECK(!parser.error());
    }
    // Laenge MaxPayload+1 -> Fehler; Laenge genau MaxPayload -> wartet nur.
    {
        slimproto::Parser parser;
        const uint32_t tooBig = static_cast<uint32_t>(slimproto::kMaxPayload) + 1;
        uint8_t hdr[8] = {'R', 'E', 'S', 'P',
                          static_cast<uint8_t>(tooBig >> 24),
                          static_cast<uint8_t>(tooBig >> 16),
                          static_cast<uint8_t>(tooBig >> 8),
                          static_cast<uint8_t>(tooBig)};
        CHECK(!parser.feed(hdr, sizeof(hdr)));

        slimproto::Parser p2;
        const uint32_t maxLen = static_cast<uint32_t>(slimproto::kMaxPayload);
        hdr[4] = static_cast<uint8_t>(maxLen >> 24);
        hdr[5] = static_cast<uint8_t>(maxLen >> 16);
        hdr[6] = static_cast<uint8_t>(maxLen >> 8);
        hdr[7] = static_cast<uint8_t>(maxLen);
        CHECK(p2.feed(hdr, sizeof(hdr)));
        slimproto::Frame out;
        CHECK(!p2.next(out));
        CHECK(!p2.error());
        // Bis auf das letzte Byte komplett, danach ein voller Leseblock.
        std::vector<uint8_t> body(maxLen-1, 0x41);
        CHECK(p2.feed(body.data(), body.size()));
        CHECK(!p2.next(out));
        std::vector<uint8_t> more(slimproto::kReadChunk, 0);
        more[0] = 0x42;
        std::memcpy(more.data()+1, "STAT", 4);
        CHECK(p2.feed(more.data(), more.size()));
        CHECK(p2.next(out) && out.payloadLen==maxLen && out.payload[maxLen-1]==0x42);
        CHECK(p2.next(out) && !std::strcmp(out.opcode,"STAT"));
    }
    // Pufferueberlauf: ein Chunk groesser als der Gesamtpuffer.
    {
        slimproto::Parser parser;
        std::vector<uint8_t> big(slimproto::kBufferSize + 1024, 0xAB);
        std::memcpy(big.data(), "STAT", 4);
        big[4] = 0; big[5] = 0; big[6] = 1; big[7] = 0;  // len 256
        CHECK(!parser.feed(big.data(), big.size()));
        CHECK(parser.overflow());
    }
    // Leere Nutzlast ist syntaktisch zulaessig.
    {
        slimproto::Parser parser;
        const auto frame = clientFrame("DBUG", {});
        CHECK(parser.feed(frame.data(), frame.size()));
        slimproto::Frame out;
        CHECK(parser.next(out) && out.payloadLen == 0);
    }
    CHECK(!slimproto::Parser{}.feed(nullptr, 0) == false);  // noop ok
}

void testBuilders() {
    // strm t (Keepalive) exakt: 't' '0' 'm' '?' '?' '?' '?' + Nullen.
    uint8_t payload[24];
    slimproto::buildStrmKeepalive24(payload);
    const uint8_t expectedT[24] = {'t', '0', 'm', '?', '?', '?', '?', 0, 0,
                                   0,   '0', 0,   0,   0,   0,   0,   0, 0,
                                   0,   0,   0,   0,   0,   0};
    CHECK(std::memcmp(payload, expectedT, 24) == 0);

    uint8_t stopPayload[24];
    slimproto::buildStrmStop24(stopPayload);
    CHECK(stopPayload[0] == 'q');
    CHECK(std::memcmp(stopPayload + 1, expectedT + 1, 23) == 0);

    // Kompletter Server-Frame: u16BE(28) | "strm" | payload.
    uint8_t frame[64];
    size_t frameLen = 0;
    CHECK(slimproto::buildServerFrame("strm", payload, 24, frame,
                                      sizeof(frame), frameLen));
    CHECK(frameLen == 30);
    CHECK(frame[0] == 0 && frame[1] == 28);
    CHECK(std::memcmp(frame + 2, "strm", 4) == 0);
    CHECK(std::memcmp(frame + 6, expectedT, 24) == 0);

    // Zu kleine Nutzlast-Grenze: u16 muss Len+4 fassen.
    uint8_t small[8];
    size_t outLen = 99;
    CHECK(!slimproto::buildServerFrame("strm", payload, 65532, small,
                                       sizeof(small), outLen));
    CHECK(outLen == 0);
    // Zu kleiner Ausgabepuffer.
    CHECK(!slimproto::buildServerFrame("strm", payload, 24, small,
                                       sizeof(small), outLen));

    // aude / setd.
    uint8_t aude[2];
    CHECK(slimproto::buildAude(true, aude) && aude[0] == 1 && aude[1] == 1);
    CHECK(slimproto::buildAude(false, aude) && aude[0] == 0 && aude[1] == 0);
    uint8_t setd[1];
    CHECK(slimproto::buildSetdPlayernameRequest(setd) && setd[0] == 0);

    // audg: NNCCNN mit Gain 0x00010000 (0 dB), dvc 1, preamp 255.
    uint8_t audg[18];
    CHECK(slimproto::buildAudg(0x00010000u, 0x00010000u, 1, 255, audg));
    CHECK(audg[0] == 0 && audg[1] == 1 && audg[2] == 0 && audg[3] == 0);
    CHECK(audg[8] == 1 && audg[9] == 255);
    CHECK(audg[10] == 0 && audg[11] == 1);

    // cont: gemessene Werte aus Versuch 5 (metaint 45000, loop 0, guids 0).
    uint8_t cont[7];
    CHECK(slimproto::buildCont(45000, 0, 0, cont));
    const uint8_t expectedCont[7] = {0x00, 0x00, 0xAF, 0xC8, 0x00, 0x00, 0x00};
    CHECK(std::memcmp(cont, expectedCont, 7) == 0);

    // RESP-Statuscode.
    const char* ok = "HTTP/1.0 200 OK\r\nContent-Type: audio/mpeg\r\n\r\n";
    CHECK(slimproto::parseHttpStatusCode(
              reinterpret_cast<const uint8_t*>(ok), std::strlen(ok)) == 200);
    const char* nf = "HTTP/1.1 404 Not Found\r\n\r\n";
    CHECK(slimproto::parseHttpStatusCode(
              reinterpret_cast<const uint8_t*>(nf), std::strlen(nf)) == 404);
    const char* junk = "kein http kopf";
    CHECK(slimproto::parseHttpStatusCode(
              reinterpret_cast<const uint8_t*>(junk), std::strlen(junk)) == 0);
    CHECK(slimproto::parseHttpStatusCode(nullptr, 0) == 0);
}

void testHeloStatSession() {
    // HELO mit UUID (Radio-Layout, Grundlaenge 36).
    HeloInfo h;
    const auto payload = heloPayloadWithUuid();
    CHECK(parseHelo(payload.data(), payload.size(), h));
    CHECK(h.deviceId == 9 && h.revision == 0);
    char macStr[18];
    formatMac(h.mac, macStr);
    CHECK_STREQ(macStr, "02:00:00:00:00:01");
    CHECK(h.hasUuid);
    CHECK(h.wlanChannelList == 0x4000);
    CHECK(h.bytesReceivedLow == 123);
    CHECK_STREQ(h.language, "DE");
    CHECK_STREQ(h.model, "baby");
    CHECK_STREQ(h.firmware, "7.7.3-r16676");
    CHECK(!h.canHttps);
    CHECK(h.hasMp3 && h.hasAac && h.hasOgg && h.hasFlac && h.hasWma);

    // Mit CanHTTPS-Token.
    auto p2 = payload;
    const char* extra = ",CanHTTPS";
    p2.insert(p2.end(), extra, extra + std::strlen(extra));
    HeloInfo h2;
    CHECK(parseHelo(p2.data(), p2.size(), h2));
    CHECK(h2.canHttps);

    // Zu kurz.
    HeloInfo h3;
    CHECK(!parseHelo(payload.data(), 19, h3));
    CHECK(!parseHelo(nullptr, 0, h3));

    // Altes Layout ohne UUID: genau 20 Byte, keine Capabilities.
    std::vector<uint8_t> old20 = {8, 1};
    const uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x09};
    old20.insert(old20.end(), mac, mac + 6);
    old20.insert(old20.end(), {0, 0});        // wlan
    old20.insert(old20.end(), {0, 0, 0, 0});  // bytes H
    old20.insert(old20.end(), {0, 0, 0, 7});  // bytes L
    old20.push_back('E'); old20.push_back('N');
    CHECK(old20.size() == 20);
    HeloInfo h4;
    CHECK(parseHelo(old20.data(), old20.size(), h4));
    CHECK(!h4.hasUuid);
    CHECK(h4.deviceId == 8);
    CHECK_STREQ(h4.language, "EN");
    CHECK(h4.capabilitiesLen == 0);

    // Caps ohne UUID ab Offset 20.
    auto old25 = old20;
    const char* c25 = "mp3,x";
    old25.insert(old25.end(), c25, c25 + std::strlen(c25));
    HeloInfo h5;
    CHECK(parseHelo(old25.data(), old25.size(), h5));
    CHECK(h5.hasMp3);

    // STAT volles Layout (Offsets §5.1 der Sequenz-Spezifikation).
    auto st = statPayload("STMt", 51);
    st[19] = 0x00; st[20] = 0x00; st[21] = 0x0A; st[22] = 0xBC;  // bytes L
    st[23] = 0x00; st[24] = 0x40;                               // signal 64
    st[43] = 0x00; st[44] = 0x00; st[45] = 0x03; st[46] = 0x84;  // 900 ms
    st[47] = 0x00; st[48] = 0x00; st[49] = 0x00; st[50] = 0x01;  // timestamp
    StatInfo info;
    CHECK(parseStat(st.data(), st.size(), info));
    CHECK(info.fullLayout);
    CHECK_STREQ(info.eventCode, "STMt");
    CHECK(info.bytesReceivedLow == 2748);
    CHECK(info.signalStrength == 64);
    CHECK(info.elapsedMilliseconds == 900);
    CHECK(info.serverTimestamp == 1);

    // STAT nur mit Event-Code.
    auto shortStat = statPayload("STMx", 4);
    StatInfo info2;
    CHECK(parseStat(shortStat.data(), shortStat.size(), info2));
    CHECK(!info2.fullLayout);
    CHECK_STREQ(info2.eventCode, "STMx");
    CHECK(!parseStat(nullptr, 0, info2));

    // Session-Zustandsfolge.
    PlayerSession session;
    CHECK(session.state() == PlayerState::kNone);
    session.onTcpConnected(100);
    CHECK(session.state() == PlayerState::kTcpConnected);
    session.onHelo(h, 110);
    CHECK(session.state() == PlayerState::kHeloReceived);
    const uint8_t setdName[] = {0, 'T', 'e', 's', 't', ' ', 'R', 'a', 'd', 'i', 'o'};
    CHECK(session.onSetd(setdName, sizeof(setdName)));
    CHECK_STREQ(session.playerName(), "Test Radio");
    CHECK(session.state() == PlayerState::kInitialized);
    const uint8_t setdOther[] = {4, 1};
    CHECK(!session.onSetd(setdOther, sizeof(setdOther)));
    CHECK_STREQ(session.playerName(), "Test Radio");
    // "nil" (Lua-nil als String) gilt als ungesetzter Playername.
    {
        PlayerSession s2;
        s2.onTcpConnected(100);
        s2.onHelo(h, 110);
        const uint8_t setdNil[] = {0, 'n', 'i', 'l'};
        CHECK(s2.onSetd(setdNil, sizeof(setdNil)));
        CHECK_STREQ(s2.playerName(), "");
        CHECK_STREQ(s2.effectiveName(), "Squeezebox Radio");
        CHECK(s2.state() == PlayerState::kInitialized);
    }
    session.onStat(info, 200);
    CHECK(session.stmTimerCount() == 1);
    session.onDisconnect(300);
    CHECK(session.state() == PlayerState::kDisconnected);
    CHECK(session.disconnects() == 1);
    session.resetConnection();
    CHECK(session.state() == PlayerState::kNone);
    CHECK_STREQ(session.playerName(), "");
}

void testCometd() {
    CHECK(cometd::jsonEscape("A\xC3") == "A?");
    CHECK(cometd::jsonEscape("\x80\"B") == "?\\\"B");
    CHECK(cometd::jsonEscape("\xED\xA0\x80") == "???");
    CHECK(cometd::jsonEscape("\xC3\xA4\xE2\x82\xAC\xF0\x9F\x8E\xB5") ==
          "\xC3\xA4\xE2\x82\xAC\xF0\x9F\x8E\xB5");
    const std::string handshakeBody =
        "{\"channel\":\"/meta/handshake\",\"id\":\"7\","
        "\"ext\":{\"mac\":\"02:00:00:00:00:01\"}}";
    CHECK(cometd::extractChannel(handshakeBody) == "/meta/handshake");
    CHECK(cometd::extractJsonIdRaw(handshakeBody) == "\"7\"");

    const std::string hs =
        cometd::buildHandshakeResponse("a1b2c3d4", "\"7\"");
    CHECK(hs.find("\"clientId\":\"a1b2c3d4\"") != std::string::npos);
    CHECK(hs.find("\"version\":\"1.0\"") != std::string::npos);
    CHECK(hs.find("\"timeout\":60000") != std::string::npos);
    CHECK(hs.find("\"successful\":true") != std::string::npos);

    const std::string connectBody =
        "{\"channel\":\"/meta/connect\",\"clientId\":\"a1b2c3d4\","
        "\"connectionType\":\"long-polling\"}";
    CHECK(cometd::extractClientId(connectBody) == "a1b2c3d4");
    const std::string unsubBody =
        "{\"id\":3,\"data\":{\"unsubscribe\":"
        "\"/a1b2c3d4/slim/playerstatus/02:00:00:00:00:01\"},"
        "\"channel\":\"/slim/unsubscribe\"}";
    CHECK(cometd::extractUnsubscribeChannel(unsubBody) ==
          "/a1b2c3d4/slim/playerstatus/02:00:00:00:00:01");
    CHECK(cometd::extractUnsubscribeChannel("{\"channel\":\"/x\"}").empty());
    const std::string mc = cometd::buildMetaConnectResponse(
        cometd::extractChannel(connectBody), "a1b2c3d4", "");
    CHECK(mc.find("\"channel\":\"/meta/connect\"") != std::string::npos);

    const std::string subBody =
        "{\"channel\":\"/meta/subscribe\","
        "\"subscription\":\"/a1b2c3d4/**\"}";
    CHECK(cometd::extractSubscription(subBody) == "/a1b2c3d4/**");

    const std::string slimSub =
        "{\"channel\":\"/slim/subscribe\",\"id\":3,"
        "\"clientId\":\"a1b2c3d4\",\"data\":{"
        "\"response\":\"/a1b2c3d4/slim/serverstatus\","
        "\"request\":[\"\",[\"serverstatus\",0,50,\"subscribe:60\"]]}}";
    CHECK(cometd::extractSlimCommand(slimSub) == "serverstatus");
    CHECK(cometd::extractResponseChannel(slimSub) ==
          "/a1b2c3d4/slim/serverstatus");
    CHECK(cometd::extractClientId(slimSub) == "a1b2c3d4");
    CHECK(cometd::extractJsonIdRaw(slimSub) == "3");

    const std::string menuBody =
        "{\"channel\":\"/slim/request\",\"data\":{"
        "\"request\":[\"02:00:00:00:00:01\",[\"menu\",0,100,\"direct:1\"]],"
        "\"response\":\"/a1b2c3d4/slim/menu/02:00:00:00:00:01\"}}";
    CHECK(cometd::extractSlimCommand(menuBody) == "menu");

    const std::string status = cometd::buildServerStatusData(0, "");
    CHECK(status.find("\"version\":\"7.999.999\"") != std::string::npos);
    CHECK(status.find("\"player count\":0") != std::string::npos);
    CHECK(status.find("\"httpport\":9000") != std::string::npos);

    const std::string dataEvent = cometd::buildSlimDataEvent(
        "/a1b2c3d4/slim/serverstatus", "3", status);
    CHECK(dataEvent.find("\"channel\":\"/a1b2c3d4/slim/serverstatus\"") !=
          std::string::npos);
    CHECK(dataEvent.find("\"ext\":{\"priority\":\"\"}") !=
          std::string::npos);

    const std::string fw = cometd::buildFirmwareStatusData();
    CHECK(fw.find("\"firmwareUpgrade\":0") != std::string::npos);
    CHECK(fw.find("Url") == std::string::npos);  // bewusst keine URL

    const std::string ps = cometd::buildPlayerStatusData(true, 36);
    CHECK(ps.find("\"mode\":\"stop\"") != std::string::npos);
    CHECK(ps.find("\"mixer volume\":36") != std::string::npos);

    CHECK(cometd::buildMenuData().find("\"item_loop\":[]") !=
          std::string::npos);
    CHECK(cometd::buildErrorEvent("x").find("\"successful\":false") !=
          std::string::npos);
    CHECK(cometd::quoted("a\"b") == "\"a\\\"b\"");
    CHECK(cometd::extractChannel("{}").empty());
    CHECK(cometd::extractSlimCommand("{}").empty());

    // 3b: playerstatus mit Wiedergabestatus (mode/isplaying).
    const std::string psPlay = cometd::buildPlayerStatusData(true, 36, true);
    CHECK(psPlay.find("\"mode\":\"play\"") != std::string::npos);
    CHECK(psPlay.find("\"isplaying\":1") != std::string::npos);
    CHECK(psPlay.find("\"mixer volume\":36") != std::string::npos);
}

void testMenuProtocol() {
    // Token-Extraktion aus gemessener Radio-Form (menu 0 100 direct:1).
    const std::string menuBody =
        "{\"channel\":\"/slim/request\",\"data\":{"
        "\"request\":[\"02:00:00:00:00:01\",[\"menu\",0,100,\"direct:1\"]],"
        "\"response\":\"/a1b2c3d4/slim/menu/02:00:00:00:00:01\"}}";
    std::vector<std::string> tokens;
    CHECK(cometd::extractSlimTokens(menuBody, tokens));
    CHECK(tokens.size() == 4);
    CHECK(tokens[0] == "menu" && tokens[1] == "0" && tokens[2] == "100" &&
          tokens[3] == "direct:1");

    // Play-Aktion mit Params als key:value-Tokens.
    const std::string playBody =
        "{\"channel\":\"/slim/request\",\"data\":{"
        "\"request\":[\"02:00:00:00:00:01\",[\"radios\",\"playlist\","
        "\"play\",0,1,\"menu:radio\",\"item_id:soma-lush-mp3\"]],"
        "\"response\":\"/a1b2c3d4/slim/menu/x\"}}";
    CHECK(cometd::extractSlimTokens(playBody, tokens));
    CHECK(tokens.size() == 7);
    CHECK(tokens[0] == "radios" && tokens[1] == "playlist" &&
          tokens[2] == "play");
    CHECK(tokens[5] == "menu:radio" && tokens[6] == "item_id:soma-lush-mp3");

    // Params als JSON-Objekt (Alternative Form).
    const std::string objBody =
        "{\"request\":[\"p\",[\"radios\",0,200]],"
        "\"params\":{\"menu\":\"radio\",\"item_id\":\"dlf-mp3\"}}";
    CHECK(cometd::extractSlimParam(objBody, "menu") == "radio");
    CHECK(cometd::extractSlimParam(objBody, "item_id") == "dlf-mp3");
    CHECK(cometd::extractSlimParam(objBody, "fehlt").empty());
    CHECK(!cometd::extractSlimTokens("{}", tokens));

    // Hardwaretest 3c (echte Radio-Form, reconnect2-Log): Das Element
    // "menu" im Array ist KEIN Key – extractSlimParam muss leer sein,
    // sonst laeuft dataForSlimCommand in die Senderliste statt ins
    // Hauptmenue (Mellwert 1" aus "direct:1").
    const std::string realMenu =
        "{\"id\":4,\"data\":{\"request\":[\"02:00:00:00:00:01\","
        "[\"menu\",0,100,\"direct:1\"]],\"response\":\"/x/slim/request\"},"
        "\"channel\":\"/slim/request\"}";
    CHECK(cometd::extractSlimParam(realMenu, "menu").empty());
    CHECK(cometd::extractSlimTokens(realMenu, tokens));
    CHECK(tokens.size() == 4 && tokens[0] == "menu");
    // Ebenso ["mixer","volume",36]: kein "volume"-JSON-Key.
    const std::string realMixer =
        "{\"data\":{\"request\":[\"p\",[\"mixer\",\"volume\",36]]}}";
    CHECK(cometd::extractSlimParam(realMixer, "volume").empty());
    // Params-Objekt-Form bleibt erkennbar (Key mit Doppelpunkt).
    const std::string paramsObj =
        "{\"request\":[[\"radios\"]],\"params\":{\"menu\":\"favorites\"}}";
    CHECK(cometd::extractSlimParam(paramsObj, "menu") == "favorites");

    // Hauptmenue-Eintrag (LMS-Form: go -> radios mit menu=radio).
    const std::string home =
        cometd::buildHomeMenuItemJson("Internetradio", "radios", "radio");
    CHECK(home.find("\"text\":\"Internetradio\"") != std::string::npos);
    CHECK(home.find("\"cmd\":[\"radios\"]") != std::string::npos);
    CHECK(home.find("\"menu\":\"radio\"") != std::string::npos);
    CHECK(home.find("\"menuStyle\":\"album\"") != std::string::npos);

    // Generischer Menue-Eintrag: node/weight/cmd voll staender (3c-Fix:
    // Favoriten als LMS-favorites/items, Listen als node "radios").
    const std::string favHome = cometd::buildMenuItemJson(
        "Favoriten", "favorites", "home", 100, {"favorites", "items"},
        "favorites", "");
    CHECK(favHome.find("\"node\":\"home\"") != std::string::npos);
    CHECK(favHome.find("\"cmd\":[\"favorites\",\"items\"]") !=
          std::string::npos);
    CHECK(favHome.find("\"weight\":100") != std::string::npos);
    const std::string allNode = cometd::buildMenuItemJson(
        "Alle Sender", "opmlallstations", "radios", 5, {"radios", "items"},
        "radio", "{\"titleStyle\":\"album\"}");
    CHECK(allNode.find("\"node\":\"radios\"") != std::string::npos);
    CHECK(allNode.find("\"titleStyle\":\"album\"") != std::string::npos);

    // Sendereintrag in LMS/XMLBrowser-Form: goAction play + params,
    // KEINE eigenen Aktionen (Play laeuft ueber die Basis).
    const std::string item = cometd::buildStationMenuItemJson(
        "SomaFM Lush", "soma-lush-mp3", "radio");
    CHECK(item.find("\"goAction\":\"play\"") != std::string::npos);
    CHECK(item.find("\"style\":\"itemplay\"") != std::string::npos);
    CHECK(item.find("\"type\":\"audio\"") != std::string::npos);
    CHECK(item.find("\"item_id\":\"soma-lush-mp3\"") != std::string::npos);
    CHECK(item.find("\"menu\":\"radio\"") != std::string::npos);
    CHECK(item.find("\"actions\"") == std::string::npos);

    // Basis-Aktionen als Map go/play/add/add-hold/more (LMS-Form).
    const std::string baseMap =
        cometd::buildStationListBaseActionsJson("radios", "radio");
    CHECK(baseMap.find("\"go\":{\"player\":0,\"cmd\":[\"radios\",\"items\"]") !=
          std::string::npos);
    CHECK(baseMap.find("\"play\":{\"player\":0,\"cmd\":[\"radios\",\"playlist\",\"play\"]") !=
          std::string::npos);
    CHECK(baseMap.find("\"nextWindow\":\"nowPlaying\"") != std::string::npos);
    CHECK(baseMap.find("\"itemsParams\":\"params\"") != std::string::npos);
    CHECK(baseMap.find("\"add-hold\"") != std::string::npos);
    CHECK(baseMap.find("\"more\"") != std::string::npos);

    // SlimBrowse-Ergebnis mit Basis-Aktionen + Fenster + Offset.
    const std::string browse = cometd::buildSlimBrowseData(
        10, 0, "Internetradio", baseMap, "{\"windowStyle\":\"text_list\"}",
        item);
    CHECK(browse.find("\"count\":10") != std::string::npos);
    CHECK(browse.find("\"offset\":0") != std::string::npos);
    CHECK(browse.find("\"base\":{\"actions\":{\"go\":{") != std::string::npos);
    CHECK(browse.find("\"item_loop\":[{") != std::string::npos);
    CHECK(browse.find("\"window\":{\"windowStyle\"") != std::string::npos);

    // menustatus exakt als Array (LMS notifyFromArray-Form, Versuch 4).
    const std::string ms = cometd::buildMenuStatusData(home, "02:00:00:00:00:01");
    CHECK(ms.find("[\"menustatus\",[{") == 0);
    CHECK(ms.find("],\"add\",\"02:00:00:00:00:01\"]") != std::string::npos);
    CHECK(cometd::buildMenuStatusData(home, "").find(",\"add\",\"all\"]") !=
          std::string::npos);

    // Direktes Hauptmenue exakt in LMS-Form (menuQuery direct:1):
    // count/offset/item_loop, kein window/base/title ("nil"-Fix 3c).
    const std::string direct =
        cometd::buildDirectMenuData(3, home);
    CHECK(direct.find("{\"count\":3,\"offset\":0,\"item_loop\":[") == 0);
    // Kein Top-Level-window (Item-window menuStyle album ist LMS-Form).
    CHECK(direct.find("\"windowStyle\"") == std::string::npos);
    CHECK(direct.find("\"base\"") == std::string::npos);
    CHECK(direct.find("\"title\"") == std::string::npos);
    CHECK(direct.find("\"text\":\"Internetradio\"") != std::string::npos);

    // playerstatus mit current_title/remote/player_name/item_loop (3c).
    const std::string ps = cometd::buildPlayerStatusData(
        true, 36, true, "SomaFM Lush", true, "Squeezebox Radio");
    CHECK(ps.find("\"mode\":\"play\"") != std::string::npos);
    CHECK(ps.find("\"current_title\":\"SomaFM Lush\"") != std::string::npos);
    CHECK(ps.find("\"remote\":1") != std::string::npos);
    CHECK(ps.find("\"player_name\":\"Squeezebox Radio\"") !=
          std::string::npos);
    // Now-Playing-Eintrag fuer "Aktueller Titel" (LMS statusQuery-Form).
    CHECK(ps.find("\"playlist_tracks\":1") != std::string::npos);
    CHECK(ps.find("\"playlist_cur_index\":0") != std::string::npos);
    CHECK(ps.find("\"item_loop\":[{\"style\":\"itemplay\"") !=
          std::string::npos);
    CHECK(ps.find("\"trackType\":\"radio\"") != std::string::npos);
    // track/artist/album sind Pflicht (NowPlayingApplet._updateTrack
    // verkettet sonst nil -> Lua-Fehler, Fenster oeffnet nie, 3c-Test).
    CHECK(ps.find("\"track\":\"SomaFM Lush\"") != std::string::npos);
    CHECK(ps.find("\"artist\":\"\"") != std::string::npos);
    CHECK(ps.find("\"album\":\"\"") != std::string::npos);
    const std::string psAlbum = cometd::buildPlayerStatusData(
        true, 36, true, "Songtitel", true, "Squeezebox Radio", true, "", false,
        "MDR Jump");
    CHECK(psAlbum.find("\"album\":\"MDR Jump\"") != std::string::npos);
    CHECK(psAlbum.find("\"track\":\"Songtitel\"") != std::string::npos);
    // Power aus (Radio-Power-Taste, D-034): power:0 + immer stop,
    // auch wenn playing=true uebergeben wird.
    const std::string psOff = cometd::buildPlayerStatusData(
        true, 36, true, "SomaFM Lush", true, "Squeezebox Radio", false);
    CHECK(psOff.find("\"power\":0") != std::string::npos);
    CHECK(psOff.find("\"mode\":\"stop\"") != std::string::npos);
    CHECK(psOff.find("\"playlist_tracks\":0") != std::string::npos);
    CHECK(psOff.find("\"item_loop\"") == std::string::npos);
    CHECK(ps.find("\"power\":1") != std::string::npos);

    // Nach ESP-Neustart kommt ggf. nur /meta/reconnect mit alter Sitzung.
    const auto restored=cometd::resumePlayerChannel("abcd1234","02:00:00:00:00:01");
    CHECK(restored=="/abcd1234/slim/playerstatus/02:00:00:00:00:01");
    CHECK(cometd::resumePlayerChannel("abcd1234","00:00:00:00:00:00").empty());
    CHECK(cometd::resumePlayerChannel("abcd/234","02:00:00:00:00:01").empty());
    CHECK(cometd::resumePlayerChannel("abcd1234","02:00:00:00:00/01").empty());
    for (const char* name : {"Sender A","Sender B"}) {
        const auto data=cometd::buildPlayerStatusData(true,2,true,"Gleicher Titel",
            true,"Test",true,"10.0",false,name,false);
        const auto push=cometd::buildSlimDataEvent(restored,"",data);
        CHECK(push.find("\"album\":\""+std::string(name)+"\"")!=std::string::npos);
        CHECK(push.find("waitingToPlay")==std::string::npos);
        CHECK(push.find("\"id\":\"\"")!=std::string::npos);
    }

    // Nur /slim/subscribe registriert einen expliziten Push-Kanal (D-034):
    // das begleitende ["status"]-Request auf /slim/request darf nicht
    // als Abo gelten, sonst landen Pushes am Player-Objekt vorbei.
    CHECK(cometd::isPlayerStatusSubscription(
              "/slim/subscribe", "status", "/3c632bd0/slim/playerstatus/02:00:00:00:00:01"));
    CHECK(cometd::isPlayerStatusSubscription(
              "/slim/subscribe", "", "/3c632bd0/slim/playerstatus/02:00:00:00:00:01"));
    CHECK(!cometd::isPlayerStatusSubscription(
              "/slim/request", "status", "/3c632bd0/slim/request"));
    CHECK(!cometd::isPlayerStatusSubscription(
              "/slim/subscribe", "serverstatus", "/3c632bd0/slim/serverstatus"));
    CHECK(!cometd::isPlayerStatusSubscription(
              "/slim/request", "radios", "/3c632bd0/slim/playerstatus/02:00:00:00:00:01"));

    // LMS-statusQuery-Felder (Versuch-4-Capture): playlist_timestamp/
    // waitingToPlay + time/rate/count gehoeren zur Now-Playing-Form.
    const std::string psTs = cometd::buildPlayerStatusData(
        true, 36, true, "SomaFM Lush", true, "Squeezebox Radio", true,
        "123.45600", true);
    CHECK(psTs.find("\"playlist_timestamp\":123.45600") != std::string::npos);
    CHECK(psTs.find("\"waitingToPlay\":1") != std::string::npos);
    CHECK(psTs.find("\"playlist repeat\":0") != std::string::npos);
    CHECK(psTs.find("\"playlist mode\":\"off\"") != std::string::npos);
    CHECK(psTs.find("\"time\":0") != std::string::npos);
    CHECK(psTs.find("\"rate\":1") != std::string::npos);
    CHECK(psTs.find("\"count\":1") != std::string::npos);
    CHECK(ps.find("\"playlist_timestamp\"") == std::string::npos);
    CHECK(ps.find("\"waitingToPlay\"") == std::string::npos);

    const std::string psStop = cometd::buildPlayerStatusData(
        true, 36, false, "SomaFM Lush", true);
    CHECK(psStop.find("\"rate\":0") != std::string::npos);
    CHECK(psStop.find("\"count\":0") != std::string::npos);
    CHECK(psStop.find("\"waitingToPlay\"") == std::string::npos);
    // Stop: kein current_title (LMS sendet null) und keine item_loop.
    CHECK(psStop.find("\"current_title\"") == std::string::npos);
    CHECK(psStop.find("\"remote\"") == std::string::npos);
    CHECK(psStop.find("\"playlist_tracks\":0") != std::string::npos);
    CHECK(psStop.find("\"item_loop\"") == std::string::npos);

    // Pause (Radio-Pause-Taste, 3c-Hardwaretest): Stream steht, aber
    // Playlist bleibt – mode "pause", tracks/item_loop/current_title
    // wie bei Wiedergabe, isplaying/rate aber 0. Sonst zeigt
    // SlimBrowser "Nichts" und Play setzt nichts fort (*plausibel*
    // nach Player.lua-Transportform ['pause','1']).
    const std::string psPause = cometd::buildPlayerStatusData(
        true, 36, false, "MDR Jump", true, "Squeezebox Radio", true, "", false,
        "MDR Jump", true);
    CHECK(psPause.find("\"mode\":\"pause\"") != std::string::npos);
    CHECK(psPause.find("\"isplaying\":0") != std::string::npos);
    CHECK(psPause.find("\"power\":1") != std::string::npos);
    CHECK(psPause.find("\"playlist_tracks\":1") != std::string::npos);
    CHECK(psPause.find("\"current_title\":\"MDR Jump\"") != std::string::npos);
    CHECK(psPause.find("\"remote\":1") != std::string::npos);
    CHECK(psPause.find("\"item_loop\":[{\"style\":\"itemplay\"") !=
          std::string::npos);
    CHECK(psPause.find("\"album\":\"MDR Jump\"") != std::string::npos);
    CHECK(psPause.find("\"rate\":0") != std::string::npos);
    CHECK(psPause.find("\"count\":1") != std::string::npos);
    // Pause gewinnt nicht gegen Wiedergabe oder Power aus.
    const std::string psPausePlay = cometd::buildPlayerStatusData(
        true, 36, true, "MDR Jump", true, "Squeezebox Radio", true, "", false,
        "MDR Jump", true);
    CHECK(psPausePlay.find("\"mode\":\"play\"") != std::string::npos);
    CHECK(psPausePlay.find("\"mode\":\"pause\"") == std::string::npos);
    const std::string psPauseOff = cometd::buildPlayerStatusData(
        true, 36, false, "MDR Jump", true, "Squeezebox Radio", false, "", false,
        "MDR Jump", true);
    CHECK(psPauseOff.find("\"mode\":\"stop\"") != std::string::npos);
    CHECK(psPauseOff.find("\"playlist_tracks\":0") != std::string::npos);
    CHECK(psPauseOff.find("\"item_loop\"") == std::string::npos);
}

void testStreamUrl() {
    streamurl::ParsedUrl u;
    // Standardport, Pfad+Query, kein expliziter Port.
    CHECK(streamurl::parseStreamUrl(
        "http://ice1.example.test/groovesalad-128-mp3?x=1", u));
    CHECK(u.valid && !u.https && u.port == 80 && !u.explicitPort);
    CHECK_STREQ(u.host, "ice1.example.test");
    CHECK_STREQ(u.path, "/groovesalad-128-mp3?x=1");

    // Expliziter Port + Userinfo + https.
    CHECK(streamurl::parseStreamUrl("https://user:pass@radio.example.test:8443/live", u));
    CHECK(u.https && u.port == 8443 && u.explicitPort && u.hasUserinfo);
    CHECK_STREQ(u.userinfo, "user:pass");
    CHECK_STREQ(u.path, "/live");

    // Fehlender Pfad -> "/"; Query ohne Pfad -> "/?...".
    CHECK(streamurl::parseStreamUrl("http://host.test", u));
    CHECK_STREQ(u.path, "/");
    CHECK(streamurl::parseStreamUrl("http://host.test?a=b", u));
    CHECK_STREQ(u.path, "/?a=b");

    // Fragment wird abgeschnitten.
    CHECK(streamurl::parseStreamUrl("http://host.test/p#frag", u));
    CHECK_STREQ(u.path, "/p");

    // Abweisungen: Schema, leerer Host, Port 0/zu gross/nicht numerisch,
    // Leerzeichen, IPv6-Klammer, nullptr/leer.
    CHECK(!streamurl::parseStreamUrl("ftp://host.test/", u));
    CHECK(!streamurl::parseStreamUrl("http:///pfad", u));
    CHECK(!streamurl::parseStreamUrl("http://host.test:0/", u));
    CHECK(!streamurl::parseStreamUrl("http://host.test:99999/", u));
    CHECK(!streamurl::parseStreamUrl("http://host.test:abc/", u));
    CHECK(!streamurl::parseStreamUrl("http://host.test/p fad", u));
    CHECK(!streamurl::parseStreamUrl("http://[::1]/", u));
    CHECK(!streamurl::parseStreamUrl("", u));
    CHECK(!streamurl::parseStreamUrl(nullptr, u));
    // Zu langer Host (>127) wird abgewiesen.
    {
        std::string longUrl = "http://";
        longUrl.append(200, 'a');
        longUrl += "/x";
        CHECK(!streamurl::parseStreamUrl(longUrl.c_str(), u));
    }

    // Format-Ableitung.
    CHECK(streamurl::inferFormatFromUrl("http://x.test/stream-aac") == 'a');
    CHECK(streamurl::inferFormatFromUrl("http://x.test/AAC") == 'a');
    CHECK(streamurl::inferFormatFromUrl("http://x.test/groovesalad-128-mp3") == 'm');
    CHECK(streamurl::inferFormatFromUrl(nullptr, 'a') == 'a');

    // IPv4-Literal.
    uint8_t ip[4] = {0, 0, 0, 0};
    CHECK(streamurl::parseIpv4Literal("192.0.2.10", ip));
    CHECK(ip[0] == 192 && ip[1] == 0 && ip[2] == 2 && ip[3] == 10);
    CHECK(!streamurl::parseIpv4Literal("256.1.1.1", ip));
    CHECK(!streamurl::parseIpv4Literal("1.2.3", ip));
    CHECK(!streamurl::parseIpv4Literal("host.test", ip));

    // Base64: bekannter Vektor "user:pass" -> "dXNlcjpwYXNz".
    char b64[32];
    CHECK(streamurl::base64Encode(
        reinterpret_cast<const uint8_t*>("user:pass"), 9, b64, sizeof(b64)));
    CHECK_STREQ(b64, "dXNlcjpwYXNz");

    // HTTP-Request exakt in Messform (Sequenz §3.2), ohne Port bei 80.
    CHECK(streamurl::parseStreamUrl("http://ice1.example.test/groovesalad-128-mp3", u));
    char req[1024];
    size_t reqLen = 0;
    CHECK(streamurl::buildHttpRequest(u, "TestAgent/1.0", req, sizeof(req), reqLen));
    const std::string expectedReq =
        "GET /groovesalad-128-mp3 HTTP/1.0\r\n"
        "Cache-Control: no-cache\r\n"
        "Connection: close\r\n"
        "Accept: */*\r\n"
        "Host: ice1.example.test\r\n"
        "Range: bytes=0-\r\n"
        "User-Agent: TestAgent/1.0\r\n"
        "Icy-MetaData: 1\r\n"
        "\r\n";
    CHECK(reqLen == expectedReq.size());
    CHECK(std::memcmp(req, expectedReq.data(), reqLen) == 0);

    // Mit Nicht-Standardport + Auth-Header.
    CHECK(streamurl::parseStreamUrl("http://user:pass@host.test:8080/live", u));
    CHECK(streamurl::buildHttpRequest(u, "UA", req, sizeof(req), reqLen));
    const std::string reqStr(req, reqLen);
    CHECK(reqStr.find("Host: host.test:8080\r\n") != std::string::npos);
    CHECK(reqStr.find("Authorization: Basic dXNlcjpwYXNz\r\n") != std::string::npos);
    // Puffer zu klein -> false.
    char tinyReq[16];
    size_t tinyLen = 0;
    CHECK(!streamurl::buildHttpRequest(u, "UA", tinyReq, sizeof(tinyReq), tinyLen));

    // Redirect-Aufloesung.
    streamurl::ParsedUrl base;
    streamurl::ParsedUrl next;
    CHECK(streamurl::parseStreamUrl("http://a.test:8080/old/dir/stream", base));
    CHECK(streamurl::resolveLocation(base, "http://b.test:9090/new", next));
    CHECK_STREQ(next.host, "b.test");
    CHECK(next.port == 9090);
    CHECK_STREQ(next.path, "/new");
    CHECK(streamurl::resolveLocation(base, "/abs/pfad", next));
    CHECK_STREQ(next.host, "a.test");
    CHECK(next.port == 8080);
    CHECK_STREQ(next.path, "/abs/pfad");
    CHECK(streamurl::resolveLocation(base, "//c.test/x", next));
    CHECK_STREQ(next.host, "c.test");
    CHECK_STREQ(next.path, "/x");
    CHECK(streamurl::resolveLocation(base, "relativ", next));
    CHECK_STREQ(next.path, "/old/dir/relativ");
    CHECK(streamurl::resolveLocation(base, "?neu=1", next));
    CHECK_STREQ(next.path, "/old/dir/stream?neu=1");
    CHECK(streamurl::resolveLocation(base, "https://d.test/s", next));
    CHECK(next.https && next.port == 443);
    CHECK(!streamurl::resolveLocation(base, "", next));
    CHECK(!streamurl::resolveLocation(base, "http://h.test:99999/", next));

    // Query-Helfer: Dekodierung + Extraktion.
    char dec[128];
    size_t decLen = 0;
    CHECK(streamurl::urlDecodeComponent("a+b%20c%3Ad", 11, dec, sizeof(dec), decLen));
    CHECK_STREQ(dec, "a b c:d");
    CHECK(!streamurl::urlDecodeComponent("a%2", 3, dec, sizeof(dec), decLen));
    CHECK(!streamurl::urlDecodeComponent("a%zz", 4, dec, sizeof(dec), decLen));
    const char* q = "url=http%3A%2F%2Fx.test%2Fy%3Fa%3D1&action=play&vol=50";
    char val[256];
    CHECK(streamurl::extractQueryParam(q, "url", val, sizeof(val)));
    CHECK_STREQ(val, "http://x.test/y?a=1");
    CHECK(streamurl::extractQueryParam(q, "vol", val, sizeof(val)));
    CHECK_STREQ(val, "50");
    CHECK(!streamurl::extractQueryParam(q, "fehlt", val, sizeof(val)));
    CHECK_STREQ(val, "");

    // formatStreamUrl rundet Standardport weg, Nicht-Standard wird behalten.
    char full[512];
    CHECK(streamurl::parseStreamUrl("http://h.test:8080/p", u));
    CHECK(streamurl::formatStreamUrl(u, full, sizeof(full)) > 0);
    CHECK_STREQ(full, "http://h.test:8080/p");
    CHECK(streamurl::parseStreamUrl("http://h.test/p", u));
    CHECK(streamurl::formatStreamUrl(u, full, sizeof(full)) > 0);
    CHECK_STREQ(full, "http://h.test/p");
}

void testRespAndStartFrame() {
    // RESP-Kopf wie Versuch 5 (HTTP-MP3): Status, Metaint, Content-Type.
    const char* respText =
        "HTTP/1.0 200 OK\r\n"
        "Content-Type: audio/mpeg\r\n"
        "icy-br: 128\r\n"
        "icy-metaint: 45000\r\n"
        "icy-name: Test Stream\r\n"
        "\r\n";
    slimproto::RespInfo info;
    CHECK(slimproto::parseRespHeaders(
        reinterpret_cast<const uint8_t*>(respText), std::strlen(respText), info));
    CHECK(info.status == 200);
    CHECK(info.icyMetaint == 45000 && info.hasMetaint);
    CHECK_STREQ(info.contentType, "audio/mpeg");
    CHECK_STREQ(info.icyName, "Test Stream");
    CHECK_STREQ(info.icyBr, "128");
    CHECK(!info.hasLocation);

    // Redirect-Kopf (case-insensitive Headernamen, gemischte Schreibweise).
    const char* redir =
        "HTTP/1.1 302 Found\r\nLOCATION: http://z.test:9000/live\r\n\r\n";
    CHECK(slimproto::parseRespHeaders(
        reinterpret_cast<const uint8_t*>(redir), std::strlen(redir), info));
    CHECK(info.status == 302 && info.hasLocation);
    CHECK_STREQ(info.location, "http://z.test:9000/live");
    CHECK(info.icyMetaint == 0 && !info.hasMetaint);

    // Kein HTTP-Kopf -> false, status 0.
    const char* junk = "kein kopf";
    CHECK(!slimproto::parseRespHeaders(
        reinterpret_cast<const uint8_t*>(junk), std::strlen(junk), info));
    CHECK(info.status == 0);
    CHECK(!slimproto::parseRespHeaders(nullptr, 0, info));

    // ICY-META-Titel (Sequenz §5.3, NUL-aufgefuellt).
    const char* meta = "StreamTitle='Oine - About You';StreamUrl='x';";
    char title[96];
    CHECK(slimproto::parseIcyStreamTitle(
        reinterpret_cast<const uint8_t*>(meta), std::strlen(meta), title,
        sizeof(title)));
    CHECK_STREQ(title, "Oine - About You");
    CHECK(!slimproto::parseIcyStreamTitle(
        reinterpret_cast<const uint8_t*>("StreamUrl='x';"), 16, title,
        sizeof(title)));

    // Direkt-Startframe MP3 exakt gegen Messmuster (Versuch 5, §3.3):
    // 's' '3' 'm' '?' '?' '?' '?' thr48 0 period10 '0' flags0 out1 0
    // replay0 port80 ip 203.0.113.7, dann Request.
    const uint8_t ip[4] = {203, 0, 113, 7};
    uint8_t payload[512];
    size_t payloadLen = 0;
    const char* request = "GET /groovesalad-128-mp3 HTTP/1.0\r\n\r\n";
    CHECK(slimproto::buildStreamStartCommand('m', ip, 80, request, payload,
                                             sizeof(payload), payloadLen));
    const uint8_t expectedHead[24] = {'s', '3', 'm', '?', '?', '?', '?',
                                      48, 0, 10, '0', 0, 1, 0,
                                      0, 0, 0, 0, 0, 80, 203, 0, 113, 7};
    CHECK(payloadLen == 24 + std::strlen(request));
    CHECK(std::memcmp(payload, expectedHead, 24) == 0);
    CHECK(std::memcmp(payload + 24, request, std::strlen(request)) == 0);

    // AAC: format 'a', Feld3 '2', threshold 20, output 0.
    CHECK(slimproto::buildStreamStartCommand('a', ip, 80, request, payload,
                                             sizeof(payload), payloadLen));
    CHECK(payload[2] == 'a' && payload[3] == '2');
    CHECK(payload[7] == 20 && payload[12] == 0);

    // Andere Formate / zu kleiner Puffer / nullptr -> false.
    CHECK(!slimproto::buildStreamStartCommand('o', ip, 80, request, payload,
                                              sizeof(payload), payloadLen));
    CHECK(!slimproto::buildStreamStartCommand('m', ip, 80, request, payload, 10,
                                              payloadLen));
    CHECK(!slimproto::buildStreamStartCommand('m', nullptr, 80, request, payload,
                                              sizeof(payload), payloadLen));

    // Lautstaerke-Mapping wie LMS: 0->0, 100->0x10000, 50->3840 (s. Code),
    // monoton und clamp bei >100.
    CHECK(slimproto::volumeToGain1616(0) == 0);
    CHECK(slimproto::volumeToGain1616(100) == 0x00010000u);
    CHECK(slimproto::volumeToGain1616(50) == 3840u);
    CHECK(slimproto::volumeToGain1616(200) == 0x00010000u);
    CHECK(slimproto::volumeToGain1616(25) < slimproto::volumeToGain1616(50));
    CHECK(slimproto::volumeToGain1616(1) > 0);
}

void testPlaybackController() {
    PlaybackController pc;
    CHECK(pc.state() == PlayState::kIdle);
    CHECK(pc.lastErrorCode() == playerror::kNone);

    // Konfiguration setzen (MP3, HTTP).
    CHECK(pc.setStation("Testsender", "http://ice1.example.test/live-128-mp3",
                        0, 128));
    CHECK(pc.station().format == 'm');
    CHECK(pc.station().bitrateKbps == 128);
    CHECK_STREQ(pc.station().name, "Testsender");

    // Ungueltige URL wird abgelehnt, alte Konfiguration bleibt.
    CHECK(!pc.setStation("Kaputt", "ftp://x/y", 'm', 0));
    CHECK(pc.lastErrorCode() == playerror::kInvalidUrl);
    CHECK_STREQ(pc.station().name, "Testsender");
    CHECK(pc.state() == PlayState::kIdle);  // kein Zustandswechsel

    // Erfolgreicher Start: beginPlay -> START_SENT, RESP 200 -> cont+PLAYING.
    pc.setPlayerCanHttps(false);
    CHECK(pc.beginPlay(1000));
    CHECK(pc.state() == PlayState::kStartSent);
    pc.markStartSent(1000);
    slimproto::RespInfo ok;
    ok.status = 200;
    ok.hasMetaint = true;
    ok.icyMetaint = 45000;
    std::strcpy(ok.contentType, "audio/mpeg");
    CHECK(pc.onResp(1200, ok) == PlayAction::kSendCont);
    CHECK(pc.state() == PlayState::kPlaying);
    CHECK(pc.metaint() == 45000);
    CHECK_STREQ(pc.contentType(), "audio/mpeg");

    // META-Titel.
    const char* meta = "StreamTitle='Mein Titel';";
    CHECK(pc.setMetaTitleFromIcy(reinterpret_cast<const uint8_t*>(meta),
                                 std::strlen(meta)));
    CHECK_STREQ(pc.metaTitle(), "Mein Titel");

    // Stop aus PLAYING (3d: STOPPED statt IDLE, Reconnect abgebrochen).
    CHECK(pc.requestStop());
    CHECK(pc.state() == PlayState::kStopped);
    CHECK_STREQ(pc.extendedStateName(), "STOPPED");
    CHECK_STREQ(pc.metaTitle(), "");
    CHECK(!pc.requestStop());  // bereits gestoppt

    // RESP 404 -> FAILED ohne cont.
    CHECK(pc.beginPlay(2000));
    pc.markStartSent(2000);
    slimproto::RespInfo nf;
    nf.status = 404;
    CHECK(pc.onResp(2100, nf) == PlayAction::kFailStop);
    CHECK(pc.state() == PlayState::kFailed);
    CHECK(pc.lastErrorCode() == playerror::kHttpStatus);

    // Veraltete RESP in FAILED wird ignoriert (kein cont).
    CHECK(pc.onResp(2200, ok) == PlayAction::kNone);
    CHECK(pc.state() == PlayState::kFailed);

    // Redirect-Folge: 301+Location -> kFollowRedirect, dann Ziel uebernehmen.
    CHECK(pc.beginPlay(3000));
    pc.markStartSent(3000);
    slimproto::RespInfo redir;
    redir.status = 301;
    redir.hasLocation = true;
    std::strcpy(redir.location, "http://z.example.test:9000/live");
    CHECK(pc.onResp(3100, redir) == PlayAction::kFollowRedirect);
    CHECK(pc.state() == PlayState::kStartSent);
    CHECK(pc.redirectsUsed() == 1);
    CHECK_STREQ(pc.pendingRedirectLocation(), "http://z.example.test:9000/live");
    streamurl::ParsedUrl base;
    streamurl::ParsedUrl next;
    CHECK(pc.currentTarget(base));
    CHECK(streamurl::resolveLocation(base, pc.pendingRedirectLocation(), next));
    pc.applyRedirectTarget(next);
    pc.markStartSent(3200);
    CHECK(pc.onResp(3300, ok) == PlayAction::kSendCont);
    CHECK(pc.state() == PlayState::kPlaying);

    // Redirect-Limit (3d.1): 5 Folgen erlaubt, 6. -> FAILED. Jede
    // Location ist eindeutig, damit die Schleifenerkennung nicht greift.
    CHECK(pc.beginPlay(4000));
    pc.markStartSent(4000);
    for (uint32_t i = 1; i <= 5; ++i) {
        slimproto::RespInfo hop = redir;
        std::snprintf(hop.location, sizeof(hop.location),
                      "http://z%u.example.test/live%u",
                      static_cast<unsigned>(i), static_cast<unsigned>(i));
        const uint32_t t = 4000 + 100 * i;
        CHECK(pc.onResp(t, hop) == PlayAction::kFollowRedirect);
        CHECK(pc.redirectsUsed() == i);
        pc.markStartSent(t);
    }
    {
        slimproto::RespInfo hop = redir;
        std::strcpy(hop.location, "http://z6.example.test/live6");
        CHECK(pc.onResp(4600, hop) == PlayAction::kFailStop);
    }
    CHECK(pc.state() == PlayState::kFailed);
    CHECK(pc.lastErrorCode() == playerror::kRedirect);

    // HTTPS ohne CanHTTPS (D-018): AUTO darf ueber den Proxy beginnen,
    // nur explizit DIRECT schlaegt fehl.
    CHECK(pc.setStation("HTTPS-Sender", "https://x.example.test/mp3", 'm', 0));
    CHECK(pc.beginPlay(5000));
    CHECK(pc.state() == PlayState::kStartSent);
    CHECK(pc.effectiveMode() ==
          streamresolver::EffectiveStreamMode::kHttpsProxy);
    pc.setStreamMode(streamresolver::StreamMode::kDirect);
    CHECK(!pc.beginPlay(5050));
    CHECK(pc.state() == PlayState::kFailed);
    CHECK(pc.lastErrorCode() == playerror::kHttpsNotDirect);
    pc.setStreamMode(streamresolver::StreamMode::kAuto);
    // Mit CanHTTPS erlaubt.
    pc.setPlayerCanHttps(true);
    CHECK(pc.beginPlay(5100));
    CHECK(pc.state() == PlayState::kStartSent);
    pc.setPlayerCanHttps(false);

    // RESP-Timeout in START_SENT.
    pc.markStartSent(5100);
    CHECK(pc.poll(5100 + 9999, 10000) == PlayAction::kNone);
    CHECK(pc.poll(5100 + 10000, 10000) == PlayAction::kFailStop);
    CHECK(pc.state() == PlayState::kFailed);
    CHECK(pc.lastErrorCode() == playerror::kRespTimeout);

    // DSCO: Grund 2 waehrend PLAYING -> FAILED; Grund 0 -> IDLE.
    CHECK(pc.setStation("Testsender", "http://ice1.example.test/live", 'm', 0));
    CHECK(pc.beginPlay(6000));
    pc.markStartSent(6000);
    CHECK(pc.onResp(6100, ok) == PlayAction::kSendCont);
    CHECK(pc.state() == PlayState::kPlaying);
    CHECK(pc.onDsco(2, 6200));
    CHECK(pc.state() == PlayState::kFailed);
    CHECK(pc.lastErrorCode() == playerror::kDsco);
    CHECK(pc.beginPlay(7000));
    pc.markStartSent(7000);
    CHECK(pc.onResp(7100, ok) == PlayAction::kSendCont);
    CHECK(!pc.onDsco(0, 7200));
    CHECK(pc.state() == PlayState::kIdle);

    // STMn -> FAILED (Format), STMs bewegt START_SENT -> PLAYING,
    // STMu zaehlt nur.
    CHECK(pc.beginPlay(8000));
    pc.markStartSent(8000);
    pc.onStatEvent("STMu", 8100);
    CHECK(pc.underrunCount() == 1);
    CHECK(pc.state() == PlayState::kStartSent);
    pc.onStatEvent("STMs", 8200);
    CHECK(pc.state() == PlayState::kPlaying);
    pc.onStatEvent("STMn", 8300);
    CHECK(pc.state() == PlayState::kFailed);
    CHECK(pc.lastErrorCode() == playerror::kFormat);

    // Content-Type-Mismatch: AAC bei MP3-Start -> FAILED.
    CHECK(pc.setStation("Testsender", "http://ice1.example.test/live", 'm', 0));
    CHECK(pc.beginPlay(9000));
    pc.markStartSent(9000);
    slimproto::RespInfo aacResp;
    aacResp.status = 200;
    std::strcpy(aacResp.contentType, "audio/aac");
    CHECK(pc.onResp(9100, aacResp) == PlayAction::kFailStop);
    CHECK(pc.lastErrorCode() == playerror::kFormat);

    // Player-Trennung waehrend PLAYING -> IDLE mit Fehler.
    CHECK(pc.beginPlay(10000));
    pc.markStartSent(10000);
    CHECK(pc.onResp(10100, ok) == PlayAction::kSendCont);
    pc.onPlayerDisconnected();
    CHECK(pc.state() == PlayState::kIdle);
    CHECK(pc.lastErrorCode() == playerror::kPlayerGone);

    // setUrl leitet Format ab und zurueckgesetzt Bitrate.
    CHECK(pc.setUrl("http://x.example.test/stream-128-aac"));
    CHECK(pc.station().format == 'a');
    CHECK(pc.station().bitrateKbps == 0);
    CHECK(!pc.setUrl("keine-url"));

    // Etappe 3d.3: ICY-Titel wird in Interpret + Titel getrennt.
    const char* icyMeta = "StreamTitle='Artist - Titel';StreamUrl='http://x/';";
    CHECK(pc.setMetaTitleFromIcy(reinterpret_cast<const uint8_t*>(icyMeta),
                                 std::strlen(icyMeta)));
    CHECK_STREQ(pc.metaArtist(), "Artist");
    CHECK_STREQ(pc.metaTitle(), "Titel");
    CHECK_STREQ(pc.displayTitle(), "Titel");

    // Aufloesung + Pufferdiagnose uebernehmen (Web/SCPI-Quellen).
    streamresolver::ResolverSession resolvedSession;
    CHECK(resolvedSession.begin("https://cdn.example.test/aac-96"));
    CHECK(resolvedSession.finish("audio/aac", 8192, 96, "CDN Sender"));
    pc.setResolvedStream(resolvedSession.result());
    CHECK(pc.resolvedFormat() == streamresolver::AudioFormat::kAac);
    CHECK(pc.currentFormat() == 'a');
    CHECK(pc.resolvedBitrateKbps() == 96);
    CHECK_STREQ(pc.resolvedUrl(), "https://cdn.example.test/aac-96");
    CHECK(pc.effectiveMode() ==
          streamresolver::EffectiveStreamMode::kHttpsProxy);
    pc.setBufferStats(1234, 16384, 987654321ULL, 123456789ULL, 2);
    CHECK(pc.bufferUsedBytes() == 1234);
    CHECK(pc.bufferCapacityBytes() == 16384);
    CHECK(pc.rxBytes() == 987654321ULL);
    CHECK(pc.txBytes() == 123456789ULL);
    CHECK(pc.proxyReconnects() == 2);

    // Begrenzte Wiederverbindung: erster Termin nach 1 s, poll meldet
    // faellig; manueller Stopp bricht ab und setzt den Zaehler zurueck.
    CHECK(pc.scheduleReconnect(20000, true));
    CHECK(pc.state() == PlayState::kReconnecting);
    CHECK_STREQ(pc.extendedStateName(), "RECONNECTING");
    CHECK(pc.reconnectAttempts() == 1);
    CHECK(!pc.reconnectDue(20999));
    CHECK(pc.reconnectDue(21000));
    CHECK(pc.poll(21000, 10000) == PlayAction::kReconnect);
    CHECK(pc.requestStop());
    CHECK(pc.state() == PlayState::kStopped);
    CHECK(pc.reconnectAttempts() == 0);
    CHECK(!pc.reconnectDue(60000));

    // Hohe Obergrenze: hoechstens 5 Versuche, danach ERROR/1015.
    for (uint32_t i = 1; i <= 5; ++i) {
        CHECK(pc.scheduleReconnect(30000, true));
        CHECK(pc.reconnectAttempts() == i);
        CHECK(pc.state() == PlayState::kReconnecting);
    }
    CHECK(!pc.scheduleReconnect(40000, true));
    CHECK(pc.state() == PlayState::kFailed);
    CHECK_STREQ(pc.extendedStateName(), "ERROR");
    CHECK(pc.lastErrorCode() == playerror::kReconnectExhausted);
    CHECK(!pc.scheduleReconnect(50000, false));

    // Nicht-retryfaehig plant nichts; Senderwechsel bricht ab.
    CHECK(pc.setStation("Testsender", "http://ice1.example.test/live", 'm', 0));
    CHECK(pc.scheduleReconnect(60000, true));
    CHECK(pc.setStation("Anderer Sender", "http://ice2.example.test/live", 'm',
                        0));
    CHECK(pc.reconnectAttempts() == 0);
    CHECK(pc.state() == PlayState::kIdle);
    // Senderwechsel setzt Aufloesungs-Vorschau + Diagnose-Zaehler zurueck
    // (keine Altwerte des vorherigen Senders in Web/SCPI).
    CHECK_STREQ(pc.resolvedUrl(), "http://ice2.example.test/live");
    pc.setBufferStats(10, 16384, 111, 222, 3);
    CHECK(pc.beginPlay(70000));
    CHECK(pc.bufferUsedBytes() == 0);
    CHECK(pc.bufferCapacityBytes() == 0);
    CHECK(pc.rxBytes() == 0);
    CHECK(pc.txBytes() == 0);
    CHECK(pc.proxyReconnects() == 0);
    CHECK_STREQ(pc.resolvedUrl(), "http://ice2.example.test/live");
}

void testScpiAndWeb() {
    PlaybackController pc;
    CHECK(pc.setStation("Testsender", "http://ice1.example.test/live-128-mp3",
                        'm', 128));
    ScpiHandler scpi;
    ScpiStatus st;
    st.playback = &pc;
    st.playerConnected = true;
    st.volume = 25;
    std::strcpy(st.ip, "192.0.2.10");
    st.rssiDbm = -62;
    st.heapFree = 123456;
    st.heapMinFree = 100000;
    st.heapMaxBlock = 90000;
    st.uptimeSeconds = 777;
    st.firmwareVersion = "0.2.0-stage03b";
    ScpiResult r;

    scpi.handle("*IDN?", st, r);
    CHECK(r.ok);
    CHECK(std::string(r.response).find("ESP32 Radio Server") != std::string::npos);
    CHECK(std::string(r.response).find("0.2.0-stage03b") != std::string::npos);

    scpi.handle("SYST:HEAP?", st, r);
    CHECK(r.ok);
    CHECK_STREQ(r.response, "123456,100000,90000");
    scpi.handle("SYST:UPT?", st, r);
    CHECK_STREQ(r.response, "777");
    scpi.handle("NET:IP?", st, r);
    CHECK_STREQ(r.response, "192.0.2.10");
    scpi.handle("NET:RSSI?", st, r);
    CHECK_STREQ(r.response, "-62");
    scpi.handle("PLAY:CONN?", st, r);
    CHECK_STREQ(r.response, "1");
    scpi.handle("PLAY:STAT?", st, r);
    CHECK_STREQ(r.response, "IDLE");
    scpi.handle("play:stat?", st, r);  // case-insensitiv
    CHECK(r.ok && std::string(r.response) == "IDLE");
    scpi.handle("PLAY:URL?", st, r);
    CHECK_STREQ(r.response, "http://ice1.example.test/live-128-mp3");
    scpi.handle("PLAY:VOL?", st, r);
    CHECK_STREQ(r.response, "25");
    scpi.handle("SYST:HEAP:MIN?", st, r);
    CHECK_STREQ(r.response, "100000");
    scpi.handle("SYST:HEAP:MAXBLOCK?", st, r);
    CHECK_STREQ(r.response, "90000");

    // Etappe 3d.2/3d.3: Streaming-Diagnose und Moduswahl. Die
    // Aufloesung fuellt Format/Bitrate/URL; der Parser liefert nur
    // Aktionen, das Glue fuehrt sie spaeter aus.
    streamresolver::ResolvedStream resolved;
    CHECK(streamurl::parseStreamUrl(
        "https://cdn.example.test/live-192-mp3", resolved.finalUrl));
    std::strcpy(resolved.finalUrlText, "https://cdn.example.test/live-192-mp3");
    std::strcpy(resolved.contentType, "audio/mpeg");
    resolved.format = streamresolver::AudioFormat::kMp3;
    resolved.icyBitrateKbps = 192;
    pc.setResolvedStream(resolved);
    pc.setIcyMetadata("Aktueller Song", "Interpret X",
                      "https://example.test/meta");
    pc.setBufferStats(4321, 16384, 123456789ULL, 987654321ULL, 3);
    scpi.handle("PLAY:MODE?", st, r);
    CHECK_STREQ(r.response, "AUTO");
    scpi.handle("PLAY:MODE PROXY", st, r);
    CHECK(r.ok && r.action == ScpiAction::kSetMode);
    CHECK(r.streamMode == streamresolver::StreamMode::kProxy);
    CHECK(pc.station().streamMode == streamresolver::StreamMode::kAuto);
    scpi.handle("PLAY:MODE bogus", st, r);
    CHECK(!r.ok && r.errorCode == -101 && r.action == ScpiAction::kNone);
    scpi.handle("play:format?", st, r);
    CHECK_STREQ(r.response, "mp3");
    scpi.handle("PLAY:BITR?", st, r);
    CHECK_STREQ(r.response, "192");
    scpi.handle("PLAY:TITLE?", st, r);
    CHECK_STREQ(r.response, "Aktueller Song");
    scpi.handle("PLAY:ARTIST?", st, r);
    CHECK_STREQ(r.response, "Interpret X");
    scpi.handle("PLAY:BUF?", st, r);
    CHECK_STREQ(r.response, "4321,16384");
    scpi.handle("PLAY:BUF:SIZE?", st, r);
    CHECK_STREQ(r.response, "16384");
    scpi.handle("PLAY:RX?", st, r);
    CHECK_STREQ(r.response, "123456789");
    scpi.handle("PLAY:TX?", st, r);
    CHECK_STREQ(r.response, "987654321");
    scpi.handle("PLAY:RECON?", st, r);
    CHECK_STREQ(r.response, "0");  // Controller-Backoff, nicht Proxy-Zaehler
    scpi.handle("PLAY:URL:RES?", st, r);
    CHECK_STREQ(r.response, "https://cdn.example.test/live-192-mp3");

    // URL setzen (quoted) -> Aktion fuer Glue, keine direkte Mutation.
    scpi.handle("PLAY:URL \"http://neu.example.test/aac-live\"", st, r);
    CHECK(r.ok && r.action == ScpiAction::kSetUrl);
    CHECK_STREQ(r.actionUrl, "http://neu.example.test/aac-live");
    CHECK_STREQ(pc.station().url, "http://ice1.example.test/live-128-mp3");
    // Ungueltige URL -> Fehlerantwort.
    scpi.handle("PLAY:URL \"ftp://x/y\"", st, r);
    CHECK(!r.ok && r.errorCode == -1001 && r.action == ScpiAction::kNone);

    // Start/Stop/Volumen als Aktionen.
    scpi.handle("PLAY:START", st, r);
    CHECK(r.ok && r.action == ScpiAction::kPlay);
    scpi.handle("PLAY:STOP", st, r);
    CHECK(r.ok && r.action == ScpiAction::kStop);
    scpi.handle("PLAY:VOL 50", st, r);
    CHECK(r.ok && r.action == ScpiAction::kSetVolume && r.volume == 50);
    scpi.handle("PLAY:VOL 0", st, r);
    CHECK(r.ok && r.volume == 0);
    scpi.handle("PLAY:VOL 101", st, r);
    CHECK(!r.ok && r.errorCode == -102);
    scpi.handle("PLAY:VOL abc", st, r);
    CHECK(!r.ok && r.errorCode == -101);
    scpi.handle("PLAY:VOL", st, r);
    CHECK(!r.ok && r.errorCode == -101);

    // Etappe 3c: STAT:* gegen die Senderdatenbank (Parser validiert,
    // Glue fuehrt aus – Mutationen hier nur als Aktionen sichtbar).
    stationstore::StationStore store;
    CHECK(store.setFavorite("dlf-mp3", true));
    CHECK(store.recordRecent("soma-lush-mp3"));
    CHECK(store.recordRecent("dlf-mp3"));
    st.stations = &store;
    scpi.handle("STAT:COUN?", st, r);
    CHECK(r.ok);
    CHECK_STREQ(r.response, "10");
    scpi.handle("STAT:LIST?", st, r);
    CHECK(r.ok);
    CHECK(std::string(r.response).find("soma-groovesalad-mp3=") !=
          std::string::npos);
    CHECK(std::string(r.response).find("dlf-mp3=Deutschlandfunk|m|128|1") !=
          std::string::npos);
    CHECK(std::string(r.response).find("soma-groovesalad-aac=") !=
          std::string::npos);
    scpi.handle("STAT:SEL?", st, r);
    CHECK_STREQ(r.response, "soma-groovesalad-mp3");
    scpi.handle("STAT:NAME?", st, r);  // Wiedergabe-Sender hat Vorrang
    CHECK_STREQ(r.response, "Testsender");
    scpi.handle("STAT:URL?", st, r);
    CHECK_STREQ(r.response, "http://ice1.example.test/live-128-mp3");
    scpi.handle("STAT:FAV:LIST?", st, r);
    CHECK_STREQ(r.response, "dlf-mp3");
    scpi.handle("STAT:REC:LIST?", st, r);
    CHECK_STREQ(r.response, "dlf-mp3,soma-lush-mp3");  // MRU-Reihenfolge
    scpi.handle("STAT:SEL soma-lush-mp3", st, r);
    CHECK(r.ok && r.action == ScpiAction::kSelectStation);
    CHECK_STREQ(r.stationId, "soma-lush-mp3");
    CHECK_STREQ(store.currentId(), "soma-groovesalad-mp3");  // Glue spaeter
    scpi.handle("STAT:SEL gibt-es-nicht", st, r);
    CHECK(!r.ok && r.errorCode == -101 && r.action == ScpiAction::kNone);
    scpi.handle("STAT:SEL", st, r);
    CHECK(!r.ok && r.errorCode == -101);
    scpi.handle("STAT:FAV:ADD mdr-jump-mp3", st, r);
    CHECK(r.ok && r.action == ScpiAction::kFavAdd);
    CHECK_STREQ(r.stationId, "mdr-jump-mp3");
    CHECK(!store.isFavorite("mdr-jump-mp3"));  // Glue fuehrt aus
    scpi.handle("STAT:FAV:DEL dlf-mp3", st, r);
    CHECK(r.ok && r.action == ScpiAction::kFavDel);
    scpi.handle("STAT:FAV:ADD unbekannt", st, r);
    CHECK(!r.ok && r.errorCode == -101);
    scpi.handle("stat:coun?", st, r);  // case-insensitiv wie bisher
    CHECK(r.ok && std::string(r.response) == "10");

    scpi.handle("*RST", st, r);
    CHECK(r.ok && r.action == ScpiAction::kReset);

    // Unbekanntes Kommando -> -100; SYST:ERR? meldet den letzten Fehler.
    scpi.handle("FOO:BAR?", st, r);
    CHECK(!r.ok && r.errorCode == -100);
    scpi.handle("SYST:ERR?", st, r);
    CHECK(!r.ok && r.errorCode == -100);
    CHECK(std::string(r.response).find("Command error") != std::string::npos);
    // Erfolgreiches Kommando loescht den Handler-Fehler.
    scpi.handle("PLAY:STAT?", st, r);
    CHECK(r.ok);
    scpi.handle("SYST:ERR?", st, r);
    CHECK(r.ok);
    CHECK_STREQ(r.response, "0,\"No error\"");

    // Wiedergabefehler des Controllers wird ueber SYST:ERR? sichtbar.
    pc.fail("HTTP 404 vom Sender", playerror::kHttpStatus);
    scpi.handle("SYST:ERR?", st, r);
    CHECK(!r.ok && r.errorCode == playerror::kHttpStatus);

    // Leere Zeile -> leere Antwort, ok.
    scpi.handle("", st, r);
    CHECK(r.ok && r.response[0] == '\0');

    // WebPage: Pflichtfelder vorhanden, Escape aktiv, keine Skripte/extern.
    WebStatus ws;
    ws.playerConnected = true;
    std::strcpy(ws.playerName, "<b>Radio</b>");
    ws.playStateName = "PLAYING";
    ws.playing = true;
    std::strcpy(ws.stationName, "Test & <Sender>");
    std::strcpy(ws.stationUrl, "http://ice1.example.test/live-128-mp3");
    ws.stationFormat = 'm';
    ws.stationBitrateKbps = 128;
    ws.metaTitle = "Titel 'x'";
    ws.metaArtist = "Interpret <x>";
    ws.resolvedUrl = "https://cdn.example.test/live-96-aac";
    ws.streamMode = "PROXY";
    ws.effectiveMode = "HTTPS_PROXY";
    ws.resolvedFormat = "aac";
    ws.contentType = "audio/aac";
    ws.lastStatus = "PLAYING";
    ws.resolvedBitrateKbps = 96;
    ws.bufferUsedBytes = 4096;
    ws.bufferCapacityBytes = 16384;
    ws.rxBytes = 123456789ULL;
    ws.txBytes = 987654321ULL;
    ws.reconnects = 2;
    ws.lastError = "";
    ws.volume = 25;
    ws.heapFree = 200000;
    ws.heapMinFree = 180000;
    ws.heapMaxBlock = 150000;
    ws.rssiDbm = -62;
    std::strcpy(ws.ip, "192.0.2.10");
    ws.uptimeSeconds = 777;
    ws.firmwareVersion = "0.2.0-stage03b";
    const std::string page = buildWebPage(ws);
    CHECK(page.find("ESP32 Radio Server") != std::string::npos);
    CHECK(page.find("PLAYING") != std::string::npos);
    CHECK(page.find("value=\"play\"") != std::string::npos);
    CHECK(page.find("value=\"stop\"") != std::string::npos);
    CHECK(page.find("value=\"restart\"") != std::string::npos);
    CHECK(page.find("name=\"url\"") != std::string::npos);
    CHECK(page.find("name=\"name\"") != std::string::npos);
    CHECK(page.find("name=\"vol\"") != std::string::npos);
    CHECK(page.find("777") != std::string::npos);        // Betriebsdauer
    CHECK(page.find("200000") != std::string::npos);     // Heap
    CHECK(page.find("-62") != std::string::npos);        // RSSI
    // Etappe 3d: Streaming-Diagnose + Moduswahl in der Web-Seite.
    CHECK(page.find("HTTPS_PROXY") != std::string::npos);
    CHECK(page.find("https://cdn.example.test/live-96-aac") !=
          std::string::npos);
    CHECK(page.find("aac / 96 kbit/s (audio/aac)") != std::string::npos);
    CHECK(page.find("4096 / 16384 Byte") != std::string::npos);
    CHECK(page.find("123456789 / 987654321 Byte") != std::string::npos);
    CHECK(page.find("name=\"mode\"") != std::string::npos);
    CHECK(page.find("value=\"PROXY\" selected") != std::string::npos);
    CHECK(page.find("Interpret <x>") == std::string::npos);
    CHECK(page.find("Interpret &lt;x&gt;") != std::string::npos);
    // Escaping: keine rohen Tags aus Nutzereingaben.
    CHECK(page.find("<b>Radio</b>") == std::string::npos);
    CHECK(page.find("&lt;b&gt;Radio&lt;/b&gt;") != std::string::npos);
    CHECK(page.find("Test & <Sender>") == std::string::npos);
    CHECK(page.find("Test &amp; &lt;Sender&gt;") != std::string::npos);
    // Keine externen Ressourcen/Skripte.
    CHECK(page.find("<script") == std::string::npos);
    CHECK(page.find("src=") == std::string::npos);
    CHECK(htmlEscape("a\"b'c&d") == "a&quot;b&#39;c&amp;d");

    // Etappe 3c: Senderliste + MRU in der Web-Oberflaeche.
    stationstore::StationStore webStore;
    CHECK(webStore.setFavorite("dlf-mp3", true));
    CHECK(webStore.recordRecent("soma-lush-mp3"));
    ws.stations = &webStore;
    const std::string page3c = buildWebPage(ws);
    CHECK(page3c.find("Senderliste") != std::string::npos);
    CHECK(page3c.find("SomaFM Groove Salad") != std::string::npos);
    CHECK(page3c.find("SomaFM Drone Zone") != std::string::npos);
    CHECK(page3c.find("Deutschlandfunk") != std::string::npos);
    CHECK(page3c.find("value=\"soma-lush-mp3\"") != std::string::npos);
    CHECK(page3c.find("value=\"station\"") != std::string::npos);  // Play
    CHECK(page3c.find("value=\"favadd\"") != std::string::npos);
    CHECK(page3c.find("value=\"favdel\"") != std::string::npos);
    CHECK(page3c.find("(aktuell)") != std::string::npos);
    CHECK(page3c.find("Zuletzt gespielt") != std::string::npos);
    CHECK(page3c.find("SomaFM Lush") != std::string::npos);
}

void testStationStore() {
    using stationstore::StationStore;
    StationStore store;
    // Eingebauter Katalog: 10 Sender, Groove Salad MP3 zuerst (Config-Default).
    CHECK(store.count() == 10);
    CHECK(store.at(0) != nullptr);
    CHECK_STREQ(store.at(0)->id, "soma-groovesalad-mp3");
    CHECK_STREQ(store.at(0)->url.c_str(), "http://ice1.somafm.com/groovesalad-128-mp3");
    CHECK(store.at(0)->format == 'm');
    CHECK(store.at(9) != nullptr);
    CHECK(store.at(10) == nullptr);
    CHECK(store.findById("dlf-mp3") != nullptr);
    CHECK(store.findById("soma-groovesalad-aac")->format == 'a');
    CHECK(store.findById("gibt-es-nicht") == nullptr);
    CHECK(store.findById("") == nullptr);
    CHECK(store.indexOfId("mdr-jump-mp3") == 9);
    // Startwert: aktueller Sender = erster Katalogeintrag, leerer MRU.
    CHECK_STREQ(store.currentId(), "soma-groovesalad-mp3");
    CHECK(store.recentCount() == 0);
    CHECK(!store.dirty());

    // Favoriten.
    CHECK(store.setFavorite("dlf-mp3", true));
    CHECK(store.isFavorite("dlf-mp3"));
    CHECK(store.favoriteCount() == 1);
    CHECK_STREQ(store.favoriteAt(0)->id, "dlf-mp3");
    CHECK(store.favoriteAt(1) == nullptr);
    CHECK(store.setFavorite("soma-lush-mp3", true));
    CHECK(store.favoriteCount() == 2);
    // Favoritenfolge = Katalogfolge (Lush vor Deutschlandfunk).
    CHECK_STREQ(store.favoriteAt(0)->id, "soma-lush-mp3");
    CHECK_STREQ(store.favoriteAt(1)->id, "dlf-mp3");
    CHECK(!store.setFavorite("unbekannt", true));
    CHECK(store.setFavorite("dlf-mp3", false));
    CHECK(!store.isFavorite("dlf-mp3"));
    CHECK(store.favoriteCount() == 1);
    CHECK(store.dirty());

    // Auswahl + MRU (Dedupe, Reihenfolge, Kappe 10).
    CHECK(store.setCurrent("soma-dronezone-mp3"));
    CHECK_STREQ(store.current()->id, "soma-dronezone-mp3");
    CHECK(!store.setCurrent("unbekannt"));
    CHECK(store.recordRecent("soma-dronezone-mp3"));
    CHECK(store.recordRecent("dlf-mp3"));
    CHECK(store.recordRecent("soma-dronezone-mp3"));  // erneut gespielt
    CHECK(store.recentCount() == 2);
    CHECK_STREQ(store.recentAt(0)->id, "soma-dronezone-mp3");
    CHECK_STREQ(store.recentAt(1)->id, "dlf-mp3");
    CHECK(store.recentAt(2) == nullptr);
    CHECK(!store.recordRecent("unbekannt"));
    // Kappe: 11 verschiedene Sender -> genau 10, aeltester faellt raus.
    const char* ids[] = {"soma-groovesalad-mp3", "soma-groovesalad-aac",
                         "soma-dronezone-mp3",   "soma-lush-mp3",
                         "soma-secretagent-mp3", "soma-fluid-mp3",
                         "soma-u80s-mp3",        "soma-missioncontrol-mp3",
                         "dlf-mp3",              "mdr-jump-mp3"};
    StationStore capped;
    for (const char* id : ids) CHECK(capped.recordRecent(id));
    CHECK(capped.recentCount() == 10);
    CHECK_STREQ(capped.recentAt(0)->id, "mdr-jump-mp3");
    CHECK(capped.recordRecent("soma-groovesalad-mp3"));
    CHECK(capped.recentCount() == 10);
    CHECK_STREQ(capped.recentAt(0)->id, "soma-groovesalad-mp3");
    CHECK_STREQ(capped.recentAt(9)->id, "soma-groovesalad-aac");

    // Benutzerdefinierter Sender: stabile ID aus URL-Hash, Dedupe per URL.
    char customId[32] = {0};
    CHECK(store.upsertCustom("Mein Sender", "http://example.test/live-128-mp3",
                             0, 0, customId, sizeof(customId)));
    CHECK(std::strncmp(customId, "custom-", 7) == 0);
    CHECK(store.count() == 11);
    const stationstore::StationEntry* custom = store.findById(customId);
    CHECK(custom != nullptr && custom->custom);
    CHECK(custom->format == 'm');
    char again[32] = {0};
    CHECK(store.upsertCustom("Umbenannt", "http://example.test/live-128-mp3",
                             'm', 192, again, sizeof(again)));
    CHECK_STREQ(again, customId);
    CHECK(store.count() == 11);
    CHECK_STREQ(store.findById(customId)->name, "Umbenannt");
    CHECK(store.findById(customId)->bitrateKbps == 192);
    CHECK(!store.upsertCustom("Kaputt", "keine-url", 0, 0, nullptr, 0));
    CHECK(!store.upsertCustom("Kaputt", "", 0, 0, nullptr, 0));

    // Kappe benutzerdefinierte Sender (14) / gesamt (24).
    StationStore full;
    char cid[32] = {0};
    for (int i = 0; i < 14; ++i) {
        char url[64];
        std::snprintf(url, sizeof(url), "http://example.test/s%d", i);
        CHECK(full.upsertCustom("X", url, 0, 0, cid, sizeof(cid)));
    }
    CHECK(full.count() == 24);
    CHECK(!full.upsertCustom("X", "http://example.test/noch-einer", 0, 0, cid,
                             sizeof(cid)));
    CHECK(full.count() == 24);

    // Persistenz-Roundtrip: Favoriten, MRU-Reihenfolge, aktueller Sender
    // (benutzerdefiniert) und Custom-Felder ueberleben den Neustart.
    StationStore saved;
    char savedId[32] = {0};
    CHECK(saved.upsertCustom("Persist Sender",
                             "http://example.test/persist-128-aac", 'a', 96,
                             savedId, sizeof(savedId)));
    CHECK(saved.setFavorite(savedId, true));
    CHECK(saved.setFavorite("dlf-mp3", true));
    CHECK(saved.setCurrent(savedId));
    CHECK(saved.recordRecent("dlf-mp3"));
    CHECK(saved.recordRecent(savedId));
    // Etappe 3d.2: Streaming-Eigenschaften persistieren, dynamischer
    // Status bleibt nur im RAM (dirty darf dadurch nicht entstehen).
    CHECK(saved.setStationStreamInfo(
        savedId, streamresolver::StreamMode::kProxy, "audio/aac",
        streamresolver::StreamKind::kDirectAudio, true,
        "https://example.test/logo.png"));
    CHECK(saved.setStationStreamMode("dlf-mp3",
                                     streamresolver::StreamMode::kDirect));
    CHECK(!saved.setStationStreamMode("gibt-es-nicht",
                                      streamresolver::StreamMode::kDirect));
    saved.clearDirty();
    saved.setLastStatus(savedId, "PLAYING");
    CHECK(!saved.dirty());
    CHECK_STREQ(saved.findById(savedId)->lastStatus, "PLAYING");
    const auto persisted=saved.serialize();
    saved.setLastStatus(savedId,std::string(120,'x').c_str());
    CHECK(std::strlen(saved.findById(savedId)->lastStatus)==stationstore::kMaxLastStatus-1);
    CHECK(saved.serialize()==persisted);
    CHECK(!saved.dirty());
    const std::string text = saved.serialize();
    CHECK(text.size() < 8192);
    CHECK(text.find("ESP32RADIO-STATIONS v2") == 0);
    StationStore loaded;
    CHECK(loaded.deserialize(text.c_str(), text.size()));
    CHECK(loaded.count() == saved.count());
    CHECK_STREQ(loaded.currentId(), savedId);
    CHECK(loaded.isFavorite(savedId));
    CHECK(loaded.isFavorite("dlf-mp3"));
    CHECK(loaded.recentCount() == 2);
    CHECK_STREQ(loaded.recentAt(0)->id, savedId);
    CHECK_STREQ(loaded.recentAt(1)->id, "dlf-mp3");
    const stationstore::StationEntry* lc = loaded.findById(savedId);
    CHECK(lc != nullptr && lc->custom && lc->format == 'a');
    CHECK(lc->bitrateKbps == 96);
    CHECK_STREQ(lc->name, "Persist Sender");
    CHECK(lc->streamMode == streamresolver::StreamMode::kProxy);
    CHECK_STREQ(lc->expectedContentType, "audio/aac");
    CHECK(lc->playlistKind == streamresolver::StreamKind::kDirectAudio);
    CHECK(lc->metadataExpected);
    CHECK_STREQ(lc->logoUrl.c_str(), "https://example.test/logo.png");
    CHECK(lc->lastStatus[0] == '\0');  // dynamischer Status nicht gespeichert
    const stationstore::StationEntry* loadedDlf =
        loaded.findById("dlf-mp3");
    CHECK(loadedDlf != nullptr &&
          loadedDlf->streamMode == streamresolver::StreamMode::kDirect);
    CHECK(text.find("stream=dlf-mp3|DIRECT|") != std::string::npos);
    CHECK(!loaded.dirty());  // frisch geladen = gespeichert

    // Fehlerfaelle: falscher Kopf -> false (Stand = Defaults), unbekannte
    // Zeilen/IDs werden ignoriert.
    StationStore bad;
    const char* junk = "FREMD\nfav=dlf-mp3\n";
    CHECK(!bad.deserialize(junk, std::strlen(junk)));
    CHECK(bad.count() == 10);
    const char* messy =
        "ESP32RADIO-STATIONS v1\n"
        "unbekannte-zeile\n"
        "fav=gibt-es-nicht\n"
        "fav=dlf-mp3\n"
        "current=gibt-es-nicht\n"
        "rec=gibt-es-nicht,dlf-mp3\n";
    StationStore tolerant;
    CHECK(tolerant.deserialize(messy, std::strlen(messy)));
    CHECK(tolerant.isFavorite("dlf-mp3"));
    CHECK_STREQ(tolerant.currentId(), "soma-groovesalad-mp3");
    CHECK(tolerant.recentCount() == 1);
    CHECK_STREQ(tolerant.recentAt(0)->id, "dlf-mp3");

    // Expliziter v1-Stand mit Custom-Zeile: Sender bleibt ladbar und
    // bekommt die 3d-Defaults (AUTO/unbekannt/kein Logo).
    StationStore legacy;
    std::string v1 = "ESP32RADIO-STATIONS v1\ncurrent=";
    v1 += savedId;
    v1 += "\ncustom=";
    v1 += savedId;
    v1 += "|Persist Sender|http://example.test/persist-128-aac|a|96\n";
    CHECK(legacy.deserialize(v1.c_str(), v1.size()));
    const stationstore::StationEntry* legacyEntry =
        legacy.findById(savedId);
    CHECK(legacyEntry != nullptr && legacyEntry->custom);
    CHECK(legacyEntry->format == 'a' && legacyEntry->bitrateKbps == 96);
    CHECK(legacyEntry->streamMode == streamresolver::StreamMode::kAuto);
    CHECK(legacyEntry->playlistKind ==
          streamresolver::StreamKind::kUnknown);
    CHECK(!legacyEntry->metadataExpected);
    CHECK(legacyEntry->logoUrl.empty());
    CHECK_STREQ(legacy.currentId(), savedId);
}

void testStreamResolver() {
    using namespace streamresolver;
    CHECK(isRedirectStatus(301));
    CHECK(isRedirectStatus(302));
    CHECK(isRedirectStatus(303));
    CHECK(isRedirectStatus(307));
    CHECK(isRedirectStatus(308));
    CHECK(!isRedirectStatus(200));
    CHECK(!isRedirectStatus(404));

    ResolverSession bad;
    CHECK(!bad.begin("ftp://example.org/x.mp3"));
    CHECK(bad.errorCode() == err::kInvalidUrl);

    ResolverSession s;
    CHECK(s.begin("http://example.org/a/b?x=1"));
    CHECK(s.redirects() == 0);
    CHECK(!s.result().https);
    // Relativer Redirect mit Dot-Segment wird normalisiert.
    CHECK(s.onRedirect("../c.mp3?y=2"));
    CHECK_STREQ(s.result().finalUrl.path, "/c.mp3?y=2");
    CHECK(s.redirects() == 1);
    // Absoluter Pfad mit ./ und ../
    CHECK(s.onRedirect("/x/./y/../z.mp3"));
    CHECK_STREQ(s.result().finalUrl.path, "/x/z.mp3");
    // Protokollrelativer Redirect behält das Schema.
    CHECK(s.onRedirect("//cdn.example.org/s.mp3"));
    CHECK_STREQ(s.result().finalUrl.host, "cdn.example.org");
    CHECK(!s.result().https);
    // Absoluter HTTPS-Redirect
    CHECK(s.onRedirect("https://cdn.example.org/aac"));
    CHECK(s.result().https);
    CHECK(s.redirects() == 4);
    CHECK(s.finish("audio/aac", 8192, 128));
    CHECK(s.result().kind == StreamKind::kDirectAudio);
    CHECK(s.result().format == AudioFormat::kAac);
    CHECK(s.result().icyMetaint == 8192);
    CHECK(s.result().icyBitrateKbps == 128);
    CHECK_STREQ(s.result().contentType, "audio/aac");

    // Schleifenerkennung A -> B -> A
    ResolverSession loop;
    CHECK(loop.begin("http://h.example/a.mp3"));
    CHECK(loop.onRedirect("/b.mp3"));
    CHECK(!loop.onRedirect("/a.mp3"));
    CHECK(loop.errorCode() == err::kRedirectLoop);

    // Nach einer Schleife darf dieselbe Session die alten Ziele neu besuchen.
    CHECK(loop.begin("http://h.example/a.mp3"));
    CHECK(loop.onRedirect("/b.mp3"));
    CHECK(loop.redirects() == 1);
    CHECK(!loop.onRedirect("http://H.EXAMPLE:80/a.mp3"));
    CHECK(loop.errorCode() == err::kRedirectLoop);

    // Grenze: 5 Redirects ok, der 6. wird abgelehnt.
    ResolverSession many;
    CHECK(many.begin("http://h.example/r0"));
    for (int i = 1; i <= 5; ++i) {
        char loc[16];
        std::snprintf(loc, sizeof(loc), "/r%d", i);
        CHECK(many.onRedirect(loc));
    }
    CHECK(!many.onRedirect("/r6"));
    CHECK(many.errorCode() == err::kTooManyRedirects);
    CHECK(many.redirects() == 5);

    // Fehlende Location
    ResolverSession noloc;
    CHECK(noloc.begin("http://h.example/a.mp3"));
    CHECK(!noloc.onRedirect(""));
    CHECK(noloc.errorCode() == err::kMissingLocation);

    // Formatklassifikation
    CHECK(formatFromContentType("audio/mpeg") == AudioFormat::kMp3);
    CHECK(formatFromContentType("Audio/MPEG; charset=binary") ==
          AudioFormat::kMp3);
    CHECK(formatFromContentType("audio/aacp") == AudioFormat::kAac);
    bool other = false;
    CHECK(formatFromContentType("audio/mp4; codecs=\"mp4a.40.2\"", &other) ==
          AudioFormat::kAac);
    CHECK(other);
    CHECK(formatFromContentType("audio/ogg") == AudioFormat::kUnsupported);
    CHECK(formatFromContentType("text/html") == AudioFormat::kUnknown);

    // finish()-Wege je Content-Type
    ResolverSession mp3;
    CHECK(mp3.begin("https://example.org/stream"));
    CHECK(mp3.finish("audio/mpeg"));
    CHECK(mp3.result().format == AudioFormat::kMp3);
    CHECK(mp3.result().https);

    ResolverSession hls;
    CHECK(hls.begin("http://example.org/live.m3u8"));
    CHECK(!hls.finish("application/vnd.apple.mpegurl"));
    CHECK(hls.errorCode() == err::kHlsUnsupported);
    CHECK(hls.result().kind == StreamKind::kHls);

    ResolverSession m3uCt;
    CHECK(m3uCt.begin("http://example.org/listen.m3u"));
    CHECK(m3uCt.finish("audio/x-mpegurl"));
    CHECK(m3uCt.result().kind == StreamKind::kM3uPlaylist);

    ResolverSession plsCt;
    CHECK(plsCt.begin("http://example.org/listen.pls"));
    CHECK(plsCt.finish("text/plain"));
    CHECK(plsCt.result().kind == StreamKind::kPlsPlaylist);

    ResolverSession fb;
    CHECK(fb.begin("http://example.org/x.mp3"));
    CHECK(fb.finish(nullptr));
    CHECK(fb.result().format == AudioFormat::kMp3);

    ResolverSession html;
    CHECK(html.begin("http://example.org/page"));
    CHECK(!html.finish("text/html"));
    CHECK(html.errorCode() == err::kUnsupported);

    ResolverSession ogg;
    CHECK(ogg.begin("http://example.org/s.ogg"));
    CHECK(!ogg.finish("audio/ogg"));
    CHECK(ogg.errorCode() == err::kUnsupported);

    // Header-Extraktion + Zahlen
    const char* headers =
        "HTTP/1.0 200 OK\r\nContent-Type: audio/mpeg\r\n"
        "icy-metaint: 8192\r\nIcy-Name: Test\r\n"
        "Location: http://x.example:8080/y\r\n\r\n";
    char val[256] = {0};
    CHECK(extractHeaderValue(headers, std::strlen(headers), "ICY-METAINT",
                             val, sizeof(val)));
    CHECK_STREQ(val, "8192");
    CHECK(extractHeaderValue(headers, std::strlen(headers), "location",
                             val, sizeof(val)));
    CHECK_STREQ(val, "http://x.example:8080/y");
    CHECK(!extractHeaderValue(headers, std::strlen(headers), "server", val,
                              sizeof(val)));
    uint32_t num = 0;
    CHECK(parseUintField(" 128 ", num));
    CHECK(num == 128);
    CHECK(!parseUintField("abc", num));
    CHECK(!parseUintField("", num));

    // Dot-Normalisierung direkt
    streamurl::ParsedUrl pu;
    CHECK(streamurl::parseStreamUrl("http://h.example/a/b/../../c/./d", pu));
    normalizePathDots(pu);
    CHECK_STREQ(pu.path, "/c/d");

    // M3U-Playlist (absolut + Titel)
    streamurl::ParsedUrl base;
    CHECK(streamurl::parseStreamUrl("http://example.org/dir/listen.m3u", base));
    const char* m3u =
        "#EXTM3U\n#EXTINF:-1,Mein Sender\n"
        "http://stream.example.org/live.mp3\n";
    PlaylistEntry ent;
    CHECK(parseM3uPlaylist(m3u, std::strlen(m3u), base, ent) == err::kOk);
    CHECK_STREQ(ent.url.host, "stream.example.org");
    CHECK_STREQ(ent.title, "Mein Sender");
    CHECK_STREQ(ent.urlText, "http://stream.example.org/live.mp3");

    // M3U relativ
    const char* m3uRel = "#EXTM3U\nrel/path.mp3\n";
    CHECK(parseM3uPlaylist(m3uRel, std::strlen(m3uRel), base, ent) ==
          err::kOk);
    CHECK_STREQ(ent.url.path, "/dir/rel/path.mp3");

    // HLS-Koerper wird als HLS erkannt (MP3-Parser und Body-Erkennung)
    const char* hlsBody =
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-STREAM-INF:BANDWIDTH=1\nmed.m3u8\n";
    CHECK(parseM3uPlaylist(hlsBody, std::strlen(hlsBody), base, ent) ==
          err::kHlsUnsupported);
    StreamKind detected = StreamKind::kUnknown;
    CHECK(parsePlaylistBody(hlsBody, std::strlen(hlsBody), base, ent,
                            &detected) == err::kHlsUnsupported);
    CHECK(detected == StreamKind::kHls);

    // Leere M3U und Groessenbegrenzung
    const char* m3uEmpty = "#EXTM3U\n# nur Kommentare\n";
    CHECK(parseM3uPlaylist(m3uEmpty, std::strlen(m3uEmpty), base, ent) ==
          err::kPlaylistEmpty);
    const std::string big(kMaxPlaylistBytes + 1, 'x');
    CHECK(parseM3uPlaylist(big.c_str(), big.size(), base, ent) ==
          err::kPlaylistTooLarge);
    CHECK(parsePlsPlaylist(big.c_str(), big.size(), base, ent) ==
          err::kPlaylistTooLarge);

    // PLS-Playlist (File1 + Titel)
    const char* pls =
        "[playlist]\nNumberOfEntries=2\n"
        "File1=http://s.example/a.mp3\nTitle1=Sender A\n"
        "File2=http://s.example/b.mp3\nTitle2=Sender B\n";
    CHECK(parsePlsPlaylist(pls, std::strlen(pls), base, ent) == err::kOk);
    CHECK_STREQ(ent.url.host, "s.example");
    CHECK_STREQ(ent.url.path, "/a.mp3");
    CHECK_STREQ(ent.title, "Sender A");
    CHECK(parsePlaylistBody(pls, std::strlen(pls), base, ent, &detected) ==
          err::kOk);
    CHECK(detected == StreamKind::kPlsPlaylist);

    // PLS nur mit File2 -> kleinste vorhandene Nummer
    const char* pls2 = "[playlist]\nFile2=http://s.example/zwei.mp3\n";
    CHECK(parsePlsPlaylist(pls2, std::strlen(pls2), base, ent) == err::kOk);
    CHECK_STREQ(ent.url.path, "/zwei.mp3");

    // Moduswahl (3d.2): AUTO direkt bei HTTP, Proxy bei HTTPS.
    StreamMode mode = StreamMode::kProxy;
    CHECK(parseStreamMode("auto", mode) && mode == StreamMode::kAuto);
    CHECK(parseStreamMode("DIRECT", mode) && mode == StreamMode::kDirect);
    CHECK(parseStreamMode("Proxy", mode) && mode == StreamMode::kProxy);
    CHECK(!parseStreamMode("getrennt", mode));
    streamurl::ParsedUrl httpUrl;
    streamurl::ParsedUrl httpsUrl;
    CHECK(streamurl::parseStreamUrl("http://h.example/a.mp3", httpUrl));
    CHECK(streamurl::parseStreamUrl("https://h.example/a.mp3", httpsUrl));
    CHECK(chooseEffectiveMode(StreamMode::kAuto, httpUrl) ==
          EffectiveStreamMode::kDirect);
    CHECK(chooseEffectiveMode(StreamMode::kAuto, httpsUrl) ==
          EffectiveStreamMode::kHttpsProxy);
    CHECK(chooseEffectiveMode(StreamMode::kProxy, httpUrl) ==
          EffectiveStreamMode::kHttpProxy);
    CHECK(chooseEffectiveMode(StreamMode::kDirect, httpsUrl) ==
          EffectiveStreamMode::kDirect);
    CHECK_STREQ(effectiveStreamModeName(EffectiveStreamMode::kHttpsProxy),
                "HTTPS_PROXY");

    int httpStatus = 0;
    CHECK(parseHttpStatusLine("HTTP/1.1 302 Found\r\n", 19, httpStatus));
    CHECK(httpStatus == 302);
    CHECK(!parseHttpStatusLine("ICY 200 OK", 10, httpStatus));
    uint64_t bigNum = 0;
    CHECK(parseUint64Field(" 12345678901 ", bigNum));
    CHECK(bigNum == 12345678901ULL);
}

void testStreamProxyCore() {
    for (size_t kib : {16, 32, 48, 64}) {
        const size_t cap = kib * 1024;
        std::vector<uint8_t> backing(cap), input(2 * cap);
        for (size_t i = 0; i < input.size(); ++i) input[i] = uint8_t(i % 251);
        RingBuffer q;
        const uint8_t* span = nullptr;
        CHECK(q.front(span, 1024) == 0 && !span);
        q.attach(backing.data(), cap);
        CHECK(q.push(input.data(), cap - 17));
        q.consume(cap - 101);
        CHECK(q.push(input.data() + cap - 17, cap - 84));
        CHECK(q.size() == cap && !q.push(input.data(), 1));
        size_t pos = cap - 101;
        while (q.size()) {
            const size_t n = q.front(span, 1024);
            CHECK(n && n <= 1024 && n <= q.size());
            if (!n) break;
            CHECK(std::memcmp(input.data() + pos, span, n) == 0);
            const size_t sent = n > 369 ? 369 : n;
            pos += sent;
            q.consume(sent);
        }
        CHECK(pos == 2 * cap - 101 && !q.front(span, 1024) && !span);
    }

    // RingBuffer: Wrap, Voll/Leer/Unter-/Ueberlauf-Zaehler.
    uint8_t storage[8] = {0};
    RingBuffer ring(storage, sizeof(storage));
    const uint8_t* abcde = reinterpret_cast<const uint8_t*>("abcde");
    CHECK(ring.push(abcde, 5));
    uint8_t peekBuf[8] = {0};
    CHECK(ring.peek(peekBuf, 3) == 3);
    CHECK(std::memcmp(peekBuf, "abc", 3) == 0);
    uint8_t first[2] = {0};
    CHECK(ring.read(first, 2) == 2);
    CHECK(std::memcmp(first, "ab", 2) == 0);
    const uint8_t* six = reinterpret_cast<const uint8_t*>("XYZ123");
    CHECK(!ring.push(six, 6));  // nur 5 frei: alles-oder-nichts
    CHECK(ring.overflowCount() == 1);
    CHECK(ring.push(six, 5));
    CHECK(ring.size() == 8);
    CHECK(ring.free() == 0);
    uint8_t all[8] = {0};
    CHECK(ring.read(all, sizeof(all)) == 8);
    CHECK(std::memcmp(all, "cdeXYZ12", 8) == 0);
    CHECK(ring.empty());
    CHECK(ring.read(all, 1) == 0);
    CHECK(ring.underflowCount() == 1);

    // Teilschreiben (Proxy Ring->Radio): peek konsumiert nichts,
    // consume(n) entfernt genau die geschriebenen n Byte.
    const uint8_t* abcd = reinterpret_cast<const uint8_t*>("abcd");
    CHECK(ring.push(abcd, 4));
    uint8_t pbuf[4] = {0};
    CHECK(ring.peek(pbuf, sizeof(pbuf)) == 4);
    CHECK(ring.size() == 4);  // peek allein veraendert nichts
    ring.consume(2);
    CHECK(ring.size() == 2);
    CHECK(ring.peek(pbuf, sizeof(pbuf)) == 2);
    CHECK(std::memcmp(pbuf, "cd", 2) == 0);
    ring.consume(99);  // gedeckelt auf den Inhalt
    CHECK(ring.empty());

    // Chunked-Decoder: byteweise gefuettert, Extension + Trailer.
    {
        const char* wireText = "5;ext=1\r\nhello\r\n0\r\nX-T: 1\r\n\r\n";
        const uint8_t* wire = reinterpret_cast<const uint8_t*>(wireText);
        const size_t wireLen = std::strlen(wireText);
        HttpChunkedDecoder dec;
        std::string decoded;
        for (size_t i = 0; i < wireLen; ++i) {
            uint8_t out[4] = {0};
            size_t off = 0;
            while (off < 1) {
                const auto res = dec.feed(wire + i, 1, out, sizeof(out));
                CHECK(!res.error);
                CHECK(res.consumed <= 1);
                decoded.append(reinterpret_cast<char*>(out), res.produced);
                off += res.consumed;
                if (res.consumed == 0 && res.produced == 0) break;
            }
        }
        CHECK(dec.done());
        CHECK_STREQ(decoded.c_str(), "hello");
        CHECK(headerValueHasChunked("gzip, Chunked"));
        CHECK(!headerValueHasChunked("gzip"));
    }
    {
        HttpChunkedDecoder dec;
        uint8_t out[8] = {0};
        const uint8_t* bad = reinterpret_cast<const uint8_t*>("Z\r\n");
        const auto res = dec.feed(bad, 3, out, sizeof(out));
        CHECK(res.error);
        CHECK(dec.error());
    }
    {
        // Ausgabepuffer voll: Rest wird nicht verbraucht.
        const char* wireText = "8\r\nabcdefgh\r\n0\r\n\r\n";
        HttpChunkedDecoder dec;
        uint8_t out[3] = {0};
        const auto res = dec.feed(reinterpret_cast<const uint8_t*>(wireText),
                                  std::strlen(wireText), out, sizeof(out));
        CHECK(!res.error);
        CHECK(res.produced == 3);
        CHECK(res.consumed < std::strlen(wireText));
    }

    // ICY-Filter: Metadatenblock ueber mehrere TCP-Fragmente verteilt.
    {
        const uint32_t metaint = 16;
        std::string meta = "StreamTitle='Artist - Titel';"
                           "StreamUrl='http://x.example/logo.jpg';";
        while (meta.size() % 16 != 0) meta.push_back('\0');
        std::string stream = "0123456789ABCDEF";
        stream.push_back(static_cast<char>(meta.size() / 16));
        stream += meta;
        stream += "abcdefghijklmnop";
        stream.push_back('\0');  // leerer Metadatenblock
        stream += "xyz";
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(stream.data());

        icy::Filter strip(metaint, icy::Filter::Mode::kStrip);
        std::string audio;
        const size_t splits[] = {3, 17, 19, 41, 42, 63};
        size_t pos = 0;
        for (size_t s : splits) {
            if (s > stream.size()) s = stream.size();
            while (pos < s) {
                uint8_t out[64] = {0};
                const auto res =
                    strip.feed(bytes + pos, s - pos, out, sizeof(out));
                CHECK(!res.error);
                audio.append(reinterpret_cast<char*>(out), res.produced);
                if (res.consumed == 0) break;
                pos += res.consumed;
            }
        }
        while (pos < stream.size()) {
            uint8_t out[64] = {0};
            const auto res = strip.feed(bytes + pos, stream.size() - pos, out,
                                        sizeof(out));
            audio.append(reinterpret_cast<char*>(out), res.produced);
            if (res.consumed == 0) break;
            pos += res.consumed;
        }
        CHECK_STREQ(audio.c_str(), "0123456789ABCDEFabcdefghijklmnopxyz");
        CHECK_STREQ(strip.artist(), "Artist");
        CHECK_STREQ(strip.title(), "Titel");
        CHECK_STREQ(strip.streamUrl(), "http://x.example/logo.jpg");
        CHECK(strip.metaBlocks() == 1);  // leerer Block wird nicht gezaehlt

        icy::Filter pass(metaint, icy::Filter::Mode::kPassThrough);
        std::string forwarded;
        pos = 0;
        while (pos < stream.size()) {
            uint8_t out[7] = {0};
            const auto res = pass.feed(bytes + pos, stream.size() - pos, out,
                                       sizeof(out));
            forwarded.append(reinterpret_cast<char*>(out), res.produced);
            if (res.consumed == 0) break;
            pos += res.consumed;
        }
        CHECK(forwarded == stream);
        CHECK_STREQ(pass.title(), "Titel");
    }
    {
        // Fehlerhafter Metadatenblock: kein Titel, Audio bleibt erhalten.
        icy::Filter f(4, icy::Filter::Mode::kStrip);
        std::string in = "abcd";
        in.push_back('\x01');
        in += "kein-titel-block";  // 16 Byte Muell
        in += "efgh";
        std::string outText;
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(in.data());
        size_t pos = 0;
        while (pos < in.size()) {
            uint8_t out[32] = {0};
            const auto res = f.feed(bytes + pos, in.size() - pos, out,
                                    sizeof(out));
            outText.append(reinterpret_cast<char*>(out), res.produced);
            if (res.consumed == 0) break;
            pos += res.consumed;
        }
        CHECK_STREQ(outText.c_str(), "abcdefgh");
        CHECK_STREQ(f.title(), "");
    }
    {
        // Textnormalisierung: Latin-1 -> UTF-8, Steuerzeichen, Kollaps.
        char out[64] = {0};
        const uint8_t latin[] = {'F', 'r', 0xFC, 'h', ' ', ' ', 0x01, 'X'};
        icy::sanitizeText(latin, sizeof(latin), out, sizeof(out));
        CHECK_STREQ(out, "Fr\xC3\xBC" "h X");
        char titleOnly[64] = {0};
        CHECK(icy::parseStreamTitle(
            reinterpret_cast<const uint8_t*>("StreamTitle='A - B';x"),
            21, titleOnly, sizeof(titleOnly)));
        CHECK_STREQ(titleOnly, "A - B");
    }
    // Reproduce a title truncated in a multibyte character, including
    // the second normalization in splitArtistTitle and the CometD push.
    for (const char* glyph : {"\xC3\xA4", "\xE2\x82\xAC", "\xF0\x9F\x8E\xB5", "\xE4"}) {
        const std::string encoded = std::strlen(glyph) == 1 ? "\xC3\xA4" : glyph;
        for (size_t room = 0; room <= encoded.size(); ++room) {
            std::string prefix(icy::kMaxTitle - 1 - room, 'A');
            std::string expected = prefix + (room == encoded.size() ? encoded : "");
            std::string meta = "StreamTitle='" + prefix + glyph + "Z';";
            meta.resize((meta.size() + 15) / 16 * 16, '\0');
            std::string frame = "X";
            frame += char(meta.size() / 16);
            frame += meta;
            icy::Filter filter(1, icy::Filter::Mode::kPassThrough);
            uint8_t bytes[256]{};
            auto result = filter.feed(reinterpret_cast<const uint8_t*>(frame.data()),
                                      frame.size(), bytes, sizeof(bytes));
            CHECK(result.produced == frame.size());
            CHECK(std::memcmp(bytes, frame.data(), frame.size()) == 0);
            CHECK(expected == filter.title());
            auto data = cometd::buildPlayerStatusData(true, 1, true, filter.title(),
                true, "Radio", true, "1.00000", false, "Station", false, "", "");
            auto event = cometd::buildSlimDataEvent("/test", "1", data);
            CHECK(event.find("\"current_title\":\"" + expected + "\"") != std::string::npos);
        }
    }
}

// Synthetische HTTP-Antworten, kein Netzwerk im regulären Testlauf.
struct BrowserFixture : rb::Transport {
    std::string response, request, first;
    std::vector<std::string> hosts;
    size_t pos = 0;
    unsigned closed = 0;
    int eof = -1;
    const char* open(const char* host, const char* req, const rb::Options&) override {
        hosts.emplace_back(host);
        request = req;
        pos = 0;
        return nullptr;
    }
    int readByte() override {
        const auto& text = hosts.size()==1 && !first.empty() ? first : response;
        return pos < text.size() ? static_cast<unsigned char>(text[pos++]) : eof;
    }
    void close() override { ++closed; }
    void body(const std::string& data) {
        response = "HTTP/1.1 200 OK\r\nContent-Length: " +
                   std::to_string(data.size()) + "\r\n\r\n" + data;
    }
};

void testWifiConsole() {
    ScpiHandler parser;
    ScpiStatus st{};
    ScpiResult result;
    auto run=[&](const std::string& line) {
        parser.handle(line.c_str(),st,result);
        CHECK(!std::strstr(result.response,"sample-key"));
        CHECK(!std::strstr(parser.lastErrorMessage(),"sample-key"));
        CHECK(result.action==ScpiAction::kNone);
        return result.ok;
    };
    CHECK(run("NET:WIFI?"));
    CHECK_STREQ(result.response,"DEFAULT");
    CHECK(!run("NET:WIFI \"Test\",\"sample-key\""));
    CHECK(result.errorCode==-1200);
    static int writes=0;
    st.stageWifi=[](const wificonfig::Profile* v) {
        ++writes;
        if (v) {
            CHECK_STREQ(v->ssid,"Köln, \"West\"");
            CHECK_STREQ(v->password,"sample-key:1\\2 ");
        }
        return true;
    };
    CHECK(run(R"(net:wifi "Köln, ""West""", "sample-key:1\2 ")"));
    CHECK_STREQ(result.response,"OK");
    CHECK(run("NET:WIFI:DEFAULT"));
    for (const char* s: {"NET:WIFI", "NET:WIFI? sample-key", "NET:WIFI:DEFAULT extra",
            "NET:WIFI \"\",\"sample-key\"", "NET:WIFI \"x\",\"1234567\"",
            "NET:WIFI \"x\",\"sample-key\" extra", "NET:WIFI \"x\",\"sample-key",
            "NET:WIFI \"x\",\"sample-key\n\"", "NET:WIFI \"x\" \"sample-key\""}) {
        CHECK(!run(s));
        CHECK(result.errorCode==-101);
    }
    CHECK(writes==2);
    wificonfig::Profile profile{};
    auto value=[](size_t a,size_t b){
        return "\""+std::string(a,'a')+"\",\""+std::string(b,'b')+"\"";
    };
    CHECK(wificonfig::parse(value(32,63).c_str(),profile));
    CHECK(wificonfig::parse(value(1,8).c_str(),profile));
    CHECK(!wificonfig::parse(value(33,8).c_str(),profile));
    CHECK(!wificonfig::parse(value(1,64).c_str(),profile));
    CHECK(!profile.ssid[0] && !profile.password[0]);
}

void testStreamProgress() {
    using namespace streamprogress;
    Monitor guard;
    const uint32_t start = UINT32_MAX-5000u;
    guard.progress(start);
    CHECK(guard.check(start+19999u,true,EAGAIN)==Result::running);
    CHECK(guard.check(start+20000u,true,0)==Result::blocked);
    CHECK(guard.check(start+20000u,false,0)==Result::silent);
    guard.progress(start+20000u);
    CHECK(guard.check(start+20001u,true,EINTR)==Result::running);
    CHECK(guard.check(start+20002u,true,ENOBUFS)==Result::running);
    CHECK(guard.check(start+20003u,true,ECONNRESET)==Result::socketError);
    CHECK(guard.check(start+20003u,true,EBADF)==Result::socketError);
    CHECK(!guard.allowRestart(false));
    for (unsigned i=0; i<5; ++i) {
        guard.progress(i*30000);
        CHECK(guard.allowRestart(true));
    }
    CHECK(!guard.allowRestart(true));
    guard.manualStart();
    CHECK(guard.allowRestart(true));
    PlaybackController pc;
    CHECK(pc.setStation("Test","https://radio.test/live",'m',0));
    CHECK(pc.beginPlay(100));
    pc.markPlaying();
    const bool retry=guard.allowRestart(pc.active());
    pc.fail("Proxy: Radio-Schreiben blockiert",playerror::kProxy);
    CHECK(pc.scheduleReconnect(20100,retry));
    CHECK(pc.poll(21100,10000)==PlayAction::kReconnect);
    pc.requestStop();
    CHECK(!pc.reconnectDue(22000));
}

void testFavoriteMenu() {
    stationstore::StationStore store;
    BrowserFixture io;
    rb::RadioBrowserClient b(io,{2,0,1000,2000});
    auto action=[&](const std::string& id,const std::string& op) {
        return favorites::handle(store,&b,id,op,[](){return true;});
    };
    const auto base=cometd::buildStationListBaseActionsJson("favorites","favorites");
    CHECK(base.find("\"radio_favorite\",\"menu\"")!=std::string::npos);
    CHECK(base.find("\"isContextMenu\":1")!=std::string::npos);
    const size_t count=store.count();
    const auto current=std::string(store.currentId());
    store.setFavorite("dlf-mp3",false);
    CHECK(action("dlf-mp3","menu").find("hinzufügen")!=std::string::npos);
    CHECK(action("dlf-mp3","add").find("Favorit gespeichert")!=std::string::npos);
    CHECK(store.isFavorite("dlf-mp3") && store.count()==count);
    CHECK(action("dlf-mp3","menu").find("entfernen")!=std::string::npos);
    CHECK(action("dlf-mp3","remove").find("Favorit entfernt")!=std::string::npos);
    CHECK(!store.isFavorite("dlf-mp3") && store.count()==count);
    CHECK(action("unknown","add").find("verfügbar")!=std::string::npos);
    io.body(R"([{"name":"Köln","url":"https://radio.test/live","codec":"MP3"}])");
    rb::browse(b,"rb.de",0,10,false);
    CHECK(action("rb-9-1","add").find("verfügbar")!=std::string::npos);
    CHECK(action("rb-1-1","menu").find("radio.test")==std::string::npos);
    const auto before=store.serialize();
    CHECK(favorites::handle(store,&b,"rb-1-1","add",[](){return false;}).find("fehlgeschlagen")!=std::string::npos);
    CHECK(before==store.serialize() && store.dirty());
    CHECK(action("rb-1-1","add").find("Favorit gespeichert")!=std::string::npos);
    CHECK(action("rb-1-1","add").find("Bereits")!=std::string::npos);
    CHECK(store.count()==count+1 && store.at(count)->favorite);
    CHECK(current==store.currentId());
    const auto data=store.serialize();
    stationstore::StationStore restored;
    CHECK(restored.deserialize(data.data(),data.size()));
    CHECK(restored.count()==count+1 && restored.at(count)->favorite);
    CHECK_STREQ(restored.at(count)->name,"Köln");
    CHECK(action("rb-1-1","remove").find("entfernt")!=std::string::npos);
    CHECK(!store.at(count)->favorite && store.count()==count+1);
    for (unsigned i=1;i<stationstore::kMaxCustom;++i) {
        const auto url="https://radio.test/"+std::to_string(i);
        CHECK(store.upsertCustom("Example",url.c_str(),'m',0,nullptr,0));
    }
    io.body(R"([{"name":"New","url":"https://radio.test/new","codec":"AAC"}])");
    rb::browse(b,"rb.fr",0,10,false);
    CHECK(action("rb-2-1","add").find("Kein freier")!=std::string::npos);
    CHECK(store.count()==stationstore::kMaxStations);
}

void testRadioNameSearch() {
    BrowserFixture io;
    rb::RadioBrowserClient b(io,{2,0,1000,2000});
    const auto menu=rb::browse(b,"rb",0,1,false);
    CHECK(menu.find("\"input\":{\"title\":\"Sendername\"}")!=std::string::npos);
    CHECK(menu.find("\"menu\":\"rb.search\"")!=std::string::npos);
    CHECK(menu.find("\"search\":\"__TAGGEDINPUT__\"")!=std::string::npos);
    CHECK(menu.find("\"count\":8")!=std::string::npos);
    CHECK(rb::browse(b,"rb",1,1,false).find("Letzte Suche")!=std::string::npos);
    std::vector<std::string> tokens;
    CHECK(cometd::extractSlimTokens(R"({"request":["",["radios","items",0,10,"menu:rb.search","search:K\u00f6ln & Jazz"]]})",tokens));
    CHECK(tokens.size()==6 && tokens[5]=="search:Köln & Jazz");
    CHECK(cometd::extractSlimParam(R"({"request":["",["radios",{"search":"\uD83C\uDFB5"}]]})","search")=="\xf0\x9f\x8e\xb5");
    CHECK(cometd::extractSlimParam(R"({"request":["",["radios",{"search":"\uD800"}]]})","search").empty());
    for (auto arg:{"","   ","__TAGGEDINPUT__","test\nbad","bad\"name"})
        CHECK(rb::browse(b,"rb.search",0,10,false,false,arg).find("itemNoAction")!=std::string::npos);
    CHECK(rb::browse(b,"rb.search",0,10,false,false,std::string(97,'x')).find("zu lang")!=std::string::npos);
    CHECK(rb::browse(b,"rb.search",0,10,true,false,"MDR").find("Pause")!=std::string::npos);
    CHECK(io.hosts.empty());
    io.body(R"([{"name":"Köln","url":"https://radio.test/live","codec":"MP3"}])");
    auto result=rb::browse(b,"rb.search",0,10,false,false,"  Köln & Jazz  ");
    CHECK(result.find("Köln")!=std::string::npos);
    CHECK(io.request.find("name=K%C3%B6ln%20%26%20Jazz")!=std::string::npos);
    CHECK(io.request.find("hidebroken=true")!=std::string::npos);
    CHECK(rb::browse(b,"rb.last",0,10,true).find("Köln")!=std::string::npos);
    CHECK(io.hosts.size()==1);
    io.body("[]");
    CHECK(rb::browse(b,"rb.search",0,10,false,false,"none").find("Keine Treffer")!=std::string::npos);
}

void testRadioBrowserMenu() {
    BrowserFixture io;
    rb::RadioBrowserClient b(io,{2,0,1000,2000});
    CHECK(rb::browse(b,"rb",0,10,false).find("Deutschland")!=std::string::npos);
    CHECK(rb::browse(b,"rb.de",0,10,true).find("Pause")!=std::string::npos);
    CHECK(io.hosts.empty());
    io.body(R"([{"name":"Köln","url":"https://one.test/a","codec":"MP3"},{"name":"Live","url":"http://two.test","codec":"AAC","hls":1}])");
    auto menu=rb::browse(b,"rb.de",0,10,false);
    CHECK(menu.find("Köln")!=std::string::npos && menu.find("one.test")==std::string::npos);
    CHECK(menu.find("rb-1-9")!=std::string::npos);
    CHECK(rb::byId(b,"rb-1-1") && !rb::byId(b,"rb-1-2"));
    CHECK(rb::browse(b,"rb.last",0,10,true).find("Köln")!=std::string::npos);
    ScpiStatus st{};
    st.browser=&b;
    ScpiHandler parser;
    ScpiResult result;
    parser.handle("RADIO:PLAY 1",st,result);
    CHECK(!result.ok);
    st.playerConnected=true;
    for (auto line:{"RADIO:PLAY 0","RADIO:PLAY 2","RADIO:PLAY 3"}) {
        parser.handle(line,st,result);
        CHECK(!result.ok);
    }
    parser.handle("RADIO:PLAY 1",st,result);
    CHECK(result.ok && result.action==ScpiAction::kBrowserPlay && result.browserIndex==0);
    io.body(R"([{"name":"Jazz","url":"http://three.test/live","codec":"AAC"}])");
    CHECK(rb::browse(b,"rb.last",10,10,false).find("rb-1-11")!=std::string::npos);
    CHECK(b.loaded()==11 && !b.more());
    CHECK(rb::browse(b,"rb.top",0,10,false).find("Jazz")!=std::string::npos);
    CHECK(!rb::byId(b,"rb-1-1") && rb::byId(b,"rb-2-1"));
    CHECK(b.offset()==0 && io.hosts.size()==7);
}

void testStationDisplay() {
    CHECK(display::details("Köln","Köln","",false,'m',0)=="MP3");
    CHECK(display::details("Song","Radio","FR · jazz",true,'a',320)==
          "Favorit · Radio · FR · jazz · AAC · 320 kbit/s");
    CHECK(display::details("Test","Test","",false,0,0).empty());
    CHECK(display::usableIcon("https://images.example.org/icon.png"));
    for (auto url:{"http://127.0.0.1/x","http://router.local/x","http://10.0.0.2/x",
                   "https://user:pass@example.org/x","https://example.org/i?key=x",
                   "file:///logo.png","no-url",""}) CHECK(!display::usableIcon(url));
    const auto json=cometd::buildPlayerStatusData(true,17,true,"Lied",true,"Radio",
        true,"23",false,"DE · MP3",false,"Björk","https://images.example.org/icon.png");
    CHECK(json.find("\"artist\":\"Björk\"")!=std::string::npos);
    CHECK(json.find("\"album\":\"DE · MP3\"")!=std::string::npos);
    CHECK(json.find("\"icon\":\"https://images.example.org/icon.png\"")!=std::string::npos);
    BrowserFixture io;
    rb::RadioBrowserClient b(io);
    io.body(R"([{"name":"Köln","url":"https://radio.test/live","codec":"MP3","countrycode":"DE","tags":"pop,rock","bitrate":320,"favicon":"https://images.example.org/icon.png"},{"name":"Other","url":"http://radio.test/2","codec":"AAC","bitrate":99999999999,"tags":null}])");
    CHECK(rb::browse(b,"rb.de",0,10,false).find("Köln")!=std::string::npos);
    CHECK(b.at(1) && !b.at(1)->bitrate && !b.at(1)->genre[0]);
    stationstore::StationStore store, restored;
    auto n=store.count();
    CHECK(favorites::handle(store,&b,"rb-1-1","add",[](){return true;}).find("gespeichert")!=std::string::npos);
    const auto text=store.serialize();
    CHECK(restored.deserialize(text.data(),text.size()));
    const auto* entry=restored.at(n);
    CHECK(entry && entry->directoryRate==320 && entry->directoryInfo=="DE · pop");
    CHECK(entry && entry->logoUrl=="https://images.example.org/icon.png");
}

void testRadioBrowserFifty() {
    BrowserFixture io;
    rb::RadioBrowserClient b(io);
    auto block=[&](unsigned start,unsigned n) {
        std::string json="[";
        for(unsigned i=0;i<n;++i) {
            std::string pos=std::to_string(start+i);
            if(i) json+=",";
            json+=R"({"name":"Köln )"+pos+R"(","url":"https://radio.test/)"+pos+R"(","codec":"MP3","bitrate":128,"countrycode":"DE","tags":"jazz","favicon":"https://img.example.org/r.png"})";
        }
        io.body(json+"]");
    };
    std::string list;
    for(unsigned i=0;i<5;++i) {
        block(i*10+1,10);
        list=rb::browse(b,i?"rb.last":"rb.fr",0,200,false,true);
        CHECK(list.empty()==(i!=4));
        CHECK(b.revision()==1 && b.loaded()==(i+1)*10);
        CHECK(io.request.find("limit=10&offset="+std::to_string(i*10)+" ")!=std::string::npos);
    }
    CHECK(list.find("\"count\":51,")!=std::string::npos);
    CHECK(list.find("rb.next.1")!=std::string::npos);
    CHECK(list.find("https://")==std::string::npos);
    for(unsigned i=1;i<=50;++i) {
        const auto* s=rb::byId(b,"rb-1-"+std::to_string(i));
        CHECK(s && s->url==std::string("https://radio.test/")+std::to_string(i));
        CHECK(s && s->bitrate==128 && display::directoryInfo(*s)=="DE · jazz" &&
              std::string(s->icon)=="https://img.example.org/r.png");
    }
    CHECK(!rb::byId(b,"rb-1-51"));
    presets::Slot saved{};
    const auto* last=rb::byId(b,"rb-1-50");
    CHECK(last && saved.online(last->name,last->url,rb::formatOf(*last)));
    CHECK(b.page().count==10 && b.offset()==0);
    auto window=rb::browse(b,"rb.fr",9,2,false);
    CHECK(window.find("Köln 10")!=std::string::npos && window.find("Köln 11")!=std::string::npos);
    CHECK(window.find("Köln 12")==std::string::npos && io.hosts.size()==5);
    block(51,3);
    list=rb::browse(b,"rb.next.1",0,200,false);
    CHECK(b.offset()==50 && b.loaded()==3 && !rb::byId(b,"rb-1-11"));
    rb::Station restored{};
    CHECK(saved.restore(restored));
    CHECK_STREQ(restored.url,"https://radio.test/50");
    CHECK_STREQ(restored.name,"Köln 50");
    CHECK(list.find("rb.prev.2")!=std::string::npos && list.find("Weiter")==std::string::npos);
    CHECK(rb::browse(b,"rb.next.1",0,200,false).find("veraltet")!=std::string::npos);
    block(1,10);
    rb::browse(b,"rb.prev.2",0,10,false);
    CHECK(b.offset()==0 && b.loaded()==10 && io.hosts.size()==7);
    io.body("broken");
    CHECK(rb::browse(b,"rb.last",10,10,false).find("fehlgeschlagen")!=std::string::npos);
    CHECK(b.loaded()==10 && rb::byId(b,"rb-3-10"));
    block(11,0);
    rb::browse(b,"rb.last",0,200,false);
    CHECK(b.loaded()==10 && !b.more());
}

void testRadioBrowser() {
    BrowserFixture io;
    rb::RadioBrowserClient client(io, {2,0,1000,2000});
    ScpiHandler parser;
    ScpiStatus st;
    st.browser = &client;
    ScpiResult result;
    auto run = [&](const char* command) {
        parser.handle(command,st,result);
        CHECK(result.action == ScpiAction::kNone);
        return result.ok;
    };
    CHECK(!run("RADIO:NEXT?"));
    CHECK(!run("RADIO:INFO? 1"));
    CHECK(!run("RADIO:SEARCH? \"\""));
    CHECK(!run("RADIO:COUNTRY? DEU"));
    CHECK(!run("RADIO:LANGUAGE? \"french"));
    CHECK(!run("RADIO:TOP? jazz"));
    CHECK(io.hosts.empty());
    io.first = "HTTP/1.1 503 Service Unavailable\r\n\r\n";
    const std::string data = R"([{"url_resolved":"https:\/\/cdn.test\/a","name":"M\u00fcnchen \ud83c\udfb5","countrycode":"DE","codec":"MP3","url":"http://old.test","geo":[{},-1.2e3,true,null]},{"name":"東京","url_resolved":"","url":"http://two.test"}])";
    io.response="HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    for (char c:data) io.response += std::string("1\r\n")+c+"\r\n";
    io.response+="0\r\n\r\n";
    CHECK(run("radio:search? \"MDR & Köln\""));
    CHECK(io.hosts.size()==2 && io.hosts[0]!=io.hosts[1] && io.closed==2);
    CHECK(io.request.find("name=MDR%20%26%20K%C3%B6ln&hidebroken=true&limit=2&offset=0 ")!=std::string::npos);
    CHECK(io.request.find("User-Agent: LogitechRadio-ESP32/")!=std::string::npos);
    CHECK(std::strstr(result.response,"München 🎵")!=nullptr);
    CHECK(std::strstr(result.response,"東京")!=nullptr);
    CHECK(run("RADIO:INFO? 1"));
    CHECK(std::strstr(result.response,"https://cdn.test/a")!=nullptr);
    CHECK(run("RADIO:INFO? 2"));
    CHECK(std::strstr(result.response,"http://two.test")!=nullptr);
    CHECK(!run("RADIO:INFO? 0"));
    CHECK(!run("RADIO:INFO? 3"));
    CHECK(!run("RADIO:PREV?"));
    CHECK(io.hosts.size()==2);
    io.body("[]");
    CHECK(!run("RADIO:NEXT?"));
    CHECK(client.offset()==0 && client.page().count==2);
    io.body(R"([{"name":"Final"}])");
    CHECK(run("RADIO:NEXT?"));
    CHECK(client.offset()==2 && io.request.find("offset=2 ")!=std::string::npos);
    CHECK(!run("RADIO:NEXT?"));
    io.body(data);
    CHECK(run("RADIO:PREV?"));
    CHECK(client.offset()==0 && client.page().count==2);
    for (const char* country: {"DE","FR","CM"}) {
        CHECK(run(("RADIO:COUNTRY? \""+std::string(country)+"\"").c_str()));
        CHECK(io.request.find(std::string("countrycode=")+country+"&")!=std::string::npos);
    }
    CHECK(run("RADIO:LANGUAGE? \"french\""));
    CHECK(io.request.find("language=french&")!=std::string::npos);
    CHECK(run("RADIO:TAG? \"jazz\""));
    CHECK(io.request.find("tag=jazz&")!=std::string::npos);
    CHECK(run("RADIO:TOP?"));
    CHECK(io.request.find("order=clickcount&reverse=true&")!=std::string::npos);
    for (auto bad: {"{}","[{}]","[", "[1]", "[]x", "[{\"name\":\"\\uD800\"}]",
                    "[{\"name\":\"\x80\"}]", "[{\"name\":\"A\"},]", "[{\"name\":\"X\"},{\"name\":\"Y\"},{\"name\":\"Z\"}]"}) {
        io.body(bad);
        CHECK(!run("RADIO:NEXT?"));
        CHECK(client.page().count==2 && client.offset()==0);
    }
    io.response="HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\n[]";
    CHECK(!run("RADIO:TOP?"));
    io.response="HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n2\r\n[]\r\n";
    CHECK(!run("RADIO:TOP?"));
    io.response="HTTP/1.1 200 OK\r\n\r\n[]";
    io.eof=-2;
    CHECK(!run("RADIO:TOP?"));
    CHECK(!run("SYST:ERR?") && result.errorCode==-1100);
    CHECK(run("RADIO:INFO? 1"));
    CHECK(run("SYST:ERR?"));
    io.eof=-1;
    CHECK(run("RADIO:TOP?"));
    CHECK(client.page().count==0);
    rb::RadioBrowserClient defaults(io);
    st.browser=&defaults;
    std::string row="{\"name\":\""+std::string(94,'A')+"東京\",\"url_resolved\":\"http://test/"+
                    std::string(400,'x')+"\",\"url\":\"https://ok.test\"}";
    std::string ten="["+row;
    for (int i=1;i<10;++i) ten+=","+row;
    io.body(ten+"]");
    CHECK(run("RADIO:SEARCH? \"MDR\""));
    CHECK(defaults.page().count==10 && std::strlen(defaults.page().rows[9].name)==94);
    CHECK_STREQ(defaults.page().rows[9].url,"https://ok.test");
    CHECK(io.request.find("limit=10&offset=0 ")!=std::string::npos);
    PlaybackController pc;
    CHECK(pc.setStation("Test","http://test.example/live",'m',128));
    CHECK(pc.beginPlay(100));
    st.playback=&pc;
    size_t calls=io.hosts.size();
    CHECK(!run("RADIO:TOP?"));
    CHECK(run("RADIO:INFO? 10"));
    CHECK(calls==io.hosts.size() && calls==io.closed);
}

// Optionaler Offline-Replay einer unveränderten HTTP/1.1-Antwort.
// Ausgabe nur als Zähler, keine externen Texte oder URLs ins Testlog.
int replayBrowser(const char* file) {
    auto* f=std::fopen(file,"rb");
    if (!f) return 2;
    BrowserFixture io;
    int c;
    while ((c=std::fgetc(f))!=EOF && io.response.size()<131072)
        io.response.push_back(static_cast<char>(c));
    std::fclose(f);
    rb::RadioBrowserClient client(io);
    char out[1600];
    const char* error=client.command("RADIO:TOP?",nullptr,out);
    if (error) { std::printf("%s\n",error); return 1; }
    unsigned urls=0;
    for (unsigned i=0;i<client.page().count;++i)
        if (client.page().rows[i].url[0]) ++urls;
    std::printf("Treffer=%u URLs=%u\n",client.page().count,urls);
    return 0;
}
}  // namespace

void testRadioPresets() {
    const auto actions=cometd::buildStationListBaseActionsJson("radios","rb.last");
    for (char key='1';key<='6';++key) {
        std::string k(1,key);
        CHECK(actions.find("\"set-preset-"+k+"\"")!=std::string::npos);
        CHECK(actions.find("\"jivefavorites\",\"set_preset\",\"key:"+k+"\"")!=std::string::npos);
        CHECK(presets::keyOf(k,false)==key);
        CHECK(presets::keyOf("preset_"+k+".single",true)==key);
    }
    CHECK(!presets::keyOf("0",false) && !presets::keyOf("7",false));
    CHECK(!presets::keyOf("",false) && !presets::keyOf("11",false));
    CHECK(!presets::keyOf("preset_1.hold",true));
    CHECK(!presets::keyOf("preset_7.single",true));
    CHECK(!presets::keyOf("preset_1.singleX",true));
    std::string data="{\"ok\":1}";
    presets::appendStatus(data,33);
    CHECK(data=="{\"ok\":1,\"preset_loop\":[1,0,0,0,0,1,0,0,0,0]}");
    presets::Slot slot{};
    rb::Station row{};
    CHECK(!slot.restore(row));
    CHECK(!slot.online("X",std::string(320,'a').c_str(),'a'));
    CHECK(slot.online("Test","https://radio.test/live",'a'));
    CHECK(slot.restore(row) && rb::formatOf(row)=='a');
    slot.url[319]='a';
    CHECK(!slot.restore(row));
}

void testWebResponse() {
    char buf[4096];
    const std::string req="GET / HTTP/1.1\r\naccept-encoding: br, GZIP;q=0.5\r\n";
    web::Response r;
    CHECK(web::count==5);
    CHECK(!r.begin("/api/scpi",req,buf,sizeof(buf)));
    CHECK(!r.begin("/../Secrets.h",req,buf,sizeof(buf)));
    CHECK(!r.begin("/",req,buf,32));
    CHECK(r.begin("/","GET / HTTP/1.1\r\nAccept-Encoding: *, gzip;q=0.00\r\n\r\n",buf,sizeof(buf)));
    CHECK(r.length==0 && std::strstr(buf,"406 Not Acceptable"));
    CHECK(r.begin("/",req+"\r\n",buf,sizeof(buf)) && r.length>0);
    CHECK(std::strstr(buf,"Content-Type: text/html; charset=utf-8"));
    for (size_t i=0;i<web::count;++i) {
        const auto& a=web::assets[i];
        CHECK(r.begin(a.path,req+"\r\n",buf,sizeof(buf)));
        CHECK(std::strstr(buf,"Content-Encoding: gzip\r\n"));
        CHECK(std::strstr(buf,"Cache-Control: no-cache\r\n"));
        CHECK(std::strstr(buf,a.etag) && std::strstr(buf,a.mime));
        CHECK(std::strstr(buf,("Content-Length: "+std::to_string(a.size)+"\r\n").c_str()));
        std::string wire;
        bool bounded=true;
        const uint8_t* p;
        while (size_t n=r.next(buf,p)) {
            if (n>512) {bounded=false; break;}
            if (n>37) n=37;
            wire.append(reinterpret_cast<const char*>(p),n);
            r.offset+=n;
        }
        CHECK(bounded && wire.substr(0,r.head)==buf);
        CHECK(wire.substr(r.head)==std::string(reinterpret_cast<const char*>(a.bytes),a.size));
        CHECK(r.begin(a.path,req+"If-None-Match: "+a.etag+"\r\n\r\n",buf,sizeof(buf)));
        CHECK(!r.length && std::strstr(buf,"304 Not Modified"));
    }
}

#include "WebPolicy.h"
static void testWebPolicy() {
    using namespace api;
    string id;
    for(auto line:{"PLAY:START","PLAY:STOP","PLAY:VOL?","PLAY:STAT?","PLAY:CONN?","NET:IP?",
                   "PLAY:VOL 0","PLAY:VOL 100","STAT:SEL A-1","STAT:FAV:ADD a","STAT:FAV:DEL b"})
        CHECK(command(line,id)==200);
    CHECK(id=="b");
    for(auto line:{"","*RST","NET:WIFI","WEB:PAIR","RADIO:PLAY 1","PLAY:URL http://x",
                   "PLAY:VOL 101","PLAY:VOL -1","PLAY:VOL 1 2","PLAY:STOP;*RST","play:stop",
                   "PLAY:START\n","STAT:SEL a/b","STAT:SEL ","PLAY:VOL  2","PLAY:MODE AUTO"})
        CHECK(command(line,id)!=200);
    CHECK(command(string("PLAY:STOP\0",10),id)==400);
    CHECK(command(string(256,'a'),id)==413);
    CHECK(command("STAT:SEL "+string(31,'a'),id)==200);
    CHECK(command("STAT:SEL "+string(32,'a'),id)==422);
    const string host="192.0.2.1:9000";
    auto parse=[&](string extra,string body=""){
        string h="POST /api/scpi HTTP/1.1\r\nHost: "+host+"\r\n"+extra+"\r\n";
        return Headers{}.parse(h+body,h.size());
    };
    CHECK(parse("Content-Length: 1\r\n","a")==200);
    CHECK(parse("Content-Length: 1\r\n","ab")==400);
    CHECK(parse("Content-Length: 1\r\nContent-Length: 1\r\n","a")==400);
    CHECK(parse("Content-Length: 1x\r\n","a")==400);
    CHECK(parse("Content-Length: 4096\r\n")==413);
    CHECK(parse("Transfer-Encoding: chunked\r\n")==400);
    CHECK(parse("Expect: 100-continue\r\n")==400);
    const string bad="GET /api/status more HTTP/1.1\r\n\r\n";
    CHECK(Headers{}.parse(bad,bad.size())==400);
    CHECK(parse("HOST: x\r\n")==400);
    CHECK(parse("Origin: a\r\norigin: b\r\n")==400);
    CHECK(parse("Authorization: a\r\nAuthorization: b\r\n")==400);
    CHECK(parse(" Origin: null\r\n")==400);
    CHECK(parse("","GET / HTTP/1.1\r\n\r\n")==400);
    Headers h;
    bool cors=false;
    auto check=[&](string m,string p,bool pages=false){return h.check(m,p,host,pages,cors);};
    CHECK(check("GET","/api/status")==403);
    h.host=host;
    CHECK(check("GET","/api/status")==200);
    CHECK(check("GET","/api/scpi")==405);
    CHECK(check("GET","/api/status?vol=1")==404);
    CHECK(check("POST","/api/scpi")==403);
    h.origin="null";
    CHECK(check("GET","/api/status")==403);
    h.origin="http://"+host;
    CHECK(check("POST","/api/scpi")==400);
    h.length=255;
    h.hasLength=true;
    CHECK(check("POST","/api/scpi")==415);
    h.type="text/plain; charset=UTF-8";
    CHECK(check("POST","/api/scpi")==200);
    h.length=256;
    CHECK(check("POST","/api/scpi")==413);
    h.length=0;
    h.origin="https://basti0772.github.io";
    h.method="POST";
    h.fields="Authorization, content-type";
    CHECK(check("OPTIONS","/api/scpi")==403);
    CHECK(check("OPTIONS","/api/scpi",true)==204 && cors);
    int actions=0, verifications=0;
    auto authorizeTest=[&](string verb) {
        return api::authorize(h,verb,"/api/scpi",host,true,cors,
            [&](const string& a){ ++verifications; return a=="test-only"; },
            [&](){ ++actions; return 200; });
    };
    CHECK(authorizeTest("OPTIONS")==204);
    CHECK(authorizeTest("GET")==405);
    CHECK(verifications==0 && actions==0);
    h.length=9;
    CHECK(authorizeTest("POST")==401);
    h.auth="wrong";
    CHECK(authorizeTest("POST")==401);
    CHECK(actions==0);
    h.auth="test-only";
    CHECK(authorizeTest("POST")==200 && actions==1);
    h.length=0;
    for(auto cmd:{"playlist","mixer","radios","play","pause","power","button"}) {
        CHECK(!allowSlim(cmd,false,true));
        CHECK(!allowSlim(cmd,true,false));
        CHECK(allowSlim(cmd,true,true));
    }
    CHECK(allowSlim("serverstatus",false,true));
    CHECK(!allowSlim("serverstatus",true,false));
    CHECK(check("OPTIONS","/api/status",true)==403);
    h.fields+=", cookie";
    CHECK(check("OPTIONS","/api/scpi",true)==403);
    h.origin+=".invalid";
    CHECK(check("GET","/api/status",true)==403);
    Limits l;
    for(int i=0;i<4;i++) CHECK(l.take(1,0,true));
    CHECK(!l.take(1,0,true));
    CHECK(!l.take(1,999,false));
    CHECK(l.take(1,1000,true));
    for(int i=0;i<5;i++) CHECK(l.take(2,1000,false));
    CHECK(!l.take(2,1000,false));
    Limits many;
    for(unsigned i=1;i<=6;++i) CHECK(many.take(i,0,false));
    CHECK(!many.take(7,0,false));
    CHECK(many.take(7,60000,false));
    Limits burst;
    for(unsigned i=0;i<15;++i) CHECK(burst.take(i%3+1,0,false));
    CHECK(!burst.take(4,0,false));
    CHECK(burst.take(4,334,false));
}

#include "RadioTransport.h"
static void testRadioTransport() {
    CHECK(!radioio::rxExpired(30999,1000));
    CHECK(radioio::rxExpired(31000,1000));
    CHECK(!radioio::rxExpired(29997,UINT32_MAX-1));
    CHECK(radioio::rxExpired(29998,UINT32_MAX-1));
    radioio::Outbox<16> q;
    std::string wire;
    unsigned calls=0;
    int quota=2;
    auto send=[&](const uint8_t* p,size_t n) {
        ++calls;
        if(quota<0) return -1;
        if(n>size_t(quota)) n=quota;
        wire.append(reinterpret_cast<const char*>(p),n);
        return int(n);
    };
    auto push=[&](const char* s,uint32_t now){
        return q.write(reinterpret_cast<const uint8_t*>(s),std::strlen(s),now,send);
    };
    CHECK(push("ABCDEF",1));
    CHECK(q.pending()==4 && wire=="AB");
    CHECK(push("GHI",2) && calls==1);
    quota=0;
    CHECK(q.poll(5,send) && calls==2 && q.pending()==7);
    quota=3;
    CHECK(q.poll(6,send) && q.pending()==4);
    CHECK(push("JK",7));
    CHECK(q.poll(8,send) && q.poll(9,send));
    CHECK(!q.pending() && wire=="ABCDEFGHIJK");
    quota=0;
    CHECK(push("1234567890123456",20));
    CHECK(!push("X",20) && q.failed());
    CHECK(!q.poll(21,send));
    q.reset();
    CHECK(push("a",UINT32_MAX-50));
    CHECK(q.poll(2948,send));
    CHECK(!q.poll(2949,send) && q.failed());
    q.reset();
    quota=-1;
    CHECK(!push("a",42));
    q.reset();
    quota=20;
    CHECK(push("Z",50) && !q.pending() && wire=="ABCDEFGHIJKZ");
    // Replay a slow reader across several keepalives and chunk boundaries.
    radioio::Outbox<8192> stream;
    std::string chunks="3\r\n[a]\r\n4\r\n[bb]\r\n";
    wire.clear();
    quota=0;
    for(unsigned char c:chunks)
        CHECK(stream.write(&c,1,1,send));
    quota=1;
    for(size_t i=0;i<chunks.size();++i) CHECK(stream.poll(2+i,send));
    CHECK(wire==chunks && !stream.pending());
    quota=0;
    calls=0;
    CHECK(push("blocked",0));
    for(uint32_t t=5;t<3000;t+=5) CHECK(q.poll(t,send));
    CHECK(calls==600 && !q.poll(3000,send) && calls==600);
    q.reset();
    CHECK(push("again",0));
    quota=-1;
    CHECK(!q.poll(1,send) && q.failed());
    q.reset();
    CHECK(!q.pending());

    radioio::Resume resume;
    const uint8_t player[]={2,0,0,0,0,1}, other[]={2,0,0,0,0,2}, empty[6]={};
    resume.lost(0,player,true,true);
    CHECK(!resume.due(500,player,false));
    CHECK(!resume.due(1000,player,true));
    CHECK(!resume.due(2999,player,true));
    CHECK(resume.due(3000,player,true));
    CHECK(!resume.due(5000,player,true));
    resume.lost(0,player,true,true);
    CHECK(!resume.due(100,other,true) && !resume.due(3000,other,true));
    resume.lost(0,player,true,true);
    CHECK(!resume.due(119000,player,true) && !resume.due(121000,player,true));
    resume.lost(0,player,true,false);
    CHECK(!resume.due(10,player,true) && !resume.due(2010,player,true));
    resume.lost(0,player,false,true);
    CHECK(!resume.due(10,player,true) && !resume.due(2010,player,true));
    resume.lost(0,empty,true,true);
    CHECK(!resume.due(10,empty,true) && !resume.due(2010,empty,true));
    resume.lost(0,player,true,true);
    CHECK(!resume.due(10,player,true));
    resume.cancel();
    CHECK(!resume.due(2100,player,true));
}

int main(int argc, char** argv) {
    testRadioTransport();
    testWebPolicy();
    testWebResponse();
    if (argc==3 && !std::strcmp(argv[1],"--radio-response")) return replayBrowser(argv[2]);
    testRadioBrowserMenu();
    testRadioNameSearch();
    testFavoriteMenu();
    testRadioBrowserFifty();
    testStationDisplay();
    testRadioPresets();
    testStreamProgress();
    testWifiConsole();
    testRadioBrowser();
    testDiscovery();
    testParserFraming();
    testBuilders();
    testHeloStatSession();
    testCometd();
    testMenuProtocol();
    testStreamUrl();
    testRespAndStartFrame();
    testPlaybackController();
    testScpiAndWeb();
    testStationStore();
    testStreamResolver();
    testStreamProxyCore();
    std::printf("Host-Tests: %d Checks, %d Fehler\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
