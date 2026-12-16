// SPDX-License-Identifier: Apache-2.0
/*
 * Qualcomm Protection Domain (PD) Mapper QMI service (SERVREG_LOCATOR_SERVICE).
 *
 * Scans firmware *.jsn protection-domain manifests and answers QMI lookups
 * over AF_QIPCRTR matching the Linux kernel pdr_interface / QMI IDL wire format.
 */

#define LOG_TAG "pd-mapper"

#include <android-base/logging.h>
#include <dirent.h>
#include <endian.h>
#include <errno.h>
#include <json/json.h>
#include <limits.h>
#include <linux/qrtr.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kServregLocatorService = 0x40;
constexpr uint32_t kServregLocatorVersion = 1;
constexpr uint32_t kServregLocatorInstance = 1;

constexpr uint16_t kServregGetDomainListReq = 0x21;
constexpr size_t kServregNameMaxLen = 64;
constexpr size_t kServregDomainListPageMax = 32;

constexpr uint8_t kQmiRequest = 0;
constexpr uint8_t kQmiResponse = 2;

constexpr uint16_t kQmiResultSuccess = 0;
constexpr uint16_t kQmiResultFailure = 1;
constexpr uint16_t kQmiErrNone = 0;
constexpr uint16_t kQmiErrMalformedMsg = 1;
constexpr uint16_t kQmiErrNotSupported = 32;

struct __attribute__((packed)) QmiHeader {
    uint8_t type;
    uint16_t txn_id;
    uint16_t msg_id;
    uint16_t msg_len;
};

struct DomainEntry {
    std::string name;
    uint32_t instance;
    uint8_t service_data_valid;
    uint32_t service_data;
};

using ServiceMap = std::map<std::string, std::vector<DomainEntry>>;

volatile sig_atomic_t g_running = 1;
volatile sig_atomic_t g_reload = 0;

void handleSignal(int sig) {
    if (sig == SIGHUP) {
        g_reload = 1;
    } else {
        g_running = 0;
    }
}

void appendLe16(std::vector<uint8_t>& out, uint16_t v) {
    uint16_t le = htole16(v);
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&le);
    out.insert(out.end(), p, p + sizeof(le));
}

void appendLe32(std::vector<uint8_t>& out, uint32_t v) {
    uint32_t le = htole32(v);
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&le);
    out.insert(out.end(), p, p + sizeof(le));
}

void appendTlv(std::vector<uint8_t>& out, uint8_t type, const std::vector<uint8_t>& value) {
    out.push_back(type);
    appendLe16(out, static_cast<uint16_t>(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}

void appendResultTlv(std::vector<uint8_t>& out, uint16_t result, uint16_t error) {
    std::vector<uint8_t> val;
    val.reserve(4);
    appendLe16(val, result);
    appendLe16(val, error);
    appendTlv(out, 0x02, val);
}

bool hasJsnSuffix(const char* name) {
    size_t len = strlen(name);
    return len > 4 && strcmp(name + len - 4, ".jsn") == 0;
}

void parseJsnFile(const std::string& path, ServiceMap& services) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return;
    }

    Json::CharReaderBuilder builder;
    Json::Value root;
    std::string errs;
    if (!Json::parseFromStream(builder, in, &root, &errs) || !root.isObject()) {
        LOG(WARNING) << "Failed to parse JSON " << path << ": " << errs;
        return;
    }

    const Json::Value& srDomain = root["sr_domain"];
    const Json::Value& srService = root["sr_service"];
    if (!srDomain.isObject() || !srService.isArray()) {
        return;
    }

    if (!srDomain["soc"].isString() || !srDomain["domain"].isString() ||
        !srDomain["subdomain"].isString() || !srDomain["qmi_instance_id"].isIntegral()) {
        return;
    }

    std::string domainPath = srDomain["soc"].asString() + "/" + srDomain["domain"].asString() + "/" +
                             srDomain["subdomain"].asString();
    if (domainPath.size() > kServregNameMaxLen) {
        LOG(WARNING) << "Skipping overlong domain path in " << path << ": " << domainPath;
        return;
    }
    uint32_t instance = srDomain["qmi_instance_id"].asUInt();

    for (const Json::Value& item : srService) {
        if (!item.isObject() || !item["provider"].isString() || !item["service"].isString()) {
            continue;
        }
        std::string key = item["provider"].asString() + "/" + item["service"].asString();
        uint8_t dataValid = item["service_data_valid"].isIntegral()
                                    ? static_cast<uint8_t>(item["service_data_valid"].asUInt() != 0)
                                    : 0;
        uint32_t data = item["service_data"].isIntegral() ? item["service_data"].asUInt() : 0;

        auto& vec = services[key];
        bool dup = std::any_of(vec.begin(), vec.end(), [&](const DomainEntry& e) {
            return e.name == domainPath && e.instance == instance;
        });
        if (!dup) {
            vec.push_back(DomainEntry{domainPath, instance, dataValid, data});
        }
    }
}

void scanDirectory(const std::string& dirPath, int depth, std::set<std::string>& visitedDirs,
                   ServiceMap& services) {
    if (depth > 3) {
        return;
    }

    char resolved[PATH_MAX];
    if (realpath(dirPath.c_str(), resolved) == nullptr) {
        return;
    }
    if (!visitedDirs.insert(resolved).second) {
        return;
    }

    DIR* dir = opendir(resolved);
    if (!dir) {
        return;
    }

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        std::string child = std::string(resolved) + "/" + ent->d_name;
        struct stat st;
        if (stat(child.c_str(), &st) != 0) {
            continue;
        }
        if (S_ISDIR(st.st_mode)) {
            scanDirectory(child, depth + 1, visitedDirs, services);
        } else if (S_ISREG(st.st_mode) && hasJsnSuffix(ent->d_name)) {
            parseJsnFile(child, services);
        }
    }
    closedir(dir);
}

void loadMappings(ServiceMap& services) {
    services.clear();
    std::set<std::string> visitedDirs;
    static const char* const kSearchDirs[] = {
            "/vendor/firmware_mnt/image",
            "/vendor/firmware_mnt",
            "/vendor/firmware",
            "/vendor/dsp",
            "/firmware/image",
    };
    for (const char* dir : kSearchDirs) {
        scanDirectory(dir, 0, visitedDirs, services);
    }
    LOG(INFO) << "Loaded " << services.size() << " protection-domain service entries";
}

bool registerQrtrServer(int sock, const struct sockaddr_qrtr& selfSq) {
    struct qrtr_ctrl_pkt pkt = {};
    pkt.cmd = htole32(QRTR_TYPE_NEW_SERVER);
    pkt.server.service = htole32(kServregLocatorService);
    pkt.server.instance = htole32(kServregLocatorVersion | (kServregLocatorInstance << 8));
    pkt.server.node = htole32(selfSq.sq_node);
    pkt.server.port = htole32(selfSq.sq_port);

    struct sockaddr_qrtr ctrlSq = {};
    ctrlSq.sq_family = AF_QIPCRTR;
    ctrlSq.sq_node = selfSq.sq_node;
    ctrlSq.sq_port = QRTR_PORT_CTRL;

    ssize_t sent = sendto(sock, &pkt, sizeof(pkt), 0,
                          reinterpret_cast<const struct sockaddr*>(&ctrlSq), sizeof(ctrlSq));
    if (sent != sizeof(pkt)) {
        PLOG(ERROR) << "Failed to register SERVREG_LOCATOR_SERVICE on QRTR";
        return false;
    }
    return true;
}

void sendQmiResponse(int sock, const struct sockaddr_qrtr& peer, uint16_t txnId, uint16_t msgId,
                     const std::vector<uint8_t>& body) {
    std::vector<uint8_t> msg(sizeof(QmiHeader) + body.size());
    QmiHeader hdr{};
    hdr.type = kQmiResponse;
    hdr.txn_id = htole16(txnId);
    hdr.msg_id = htole16(msgId);
    hdr.msg_len = htole16(static_cast<uint16_t>(body.size()));
    memcpy(msg.data(), &hdr, sizeof(hdr));
    if (!body.empty()) {
        memcpy(msg.data() + sizeof(hdr), body.data(), body.size());
    }

    ssize_t sent = sendto(sock, msg.data(), msg.size(), 0,
                          reinterpret_cast<const struct sockaddr*>(&peer), sizeof(peer));
    if (sent < 0) {
        PLOG(WARNING) << "Failed sending QMI response msg_id=0x" << std::hex << msgId;
    }
}

void handleGetDomainList(int sock, const struct sockaddr_qrtr& peer, uint16_t txnId,
                         const uint8_t* payload, size_t payloadLen, ServiceMap& services) {
    bool hasServiceName = false;
    std::string serviceName;
    uint32_t domainOffset = 0;

    size_t pos = 0;
    while (pos + 3 <= payloadLen) {
        uint8_t tlvType = payload[pos];
        uint16_t tlvLen = static_cast<uint16_t>(payload[pos + 1]) |
                          (static_cast<uint16_t>(payload[pos + 2]) << 8);
        pos += 3;
        if (pos + tlvLen > payloadLen) {
            std::vector<uint8_t> body;
            appendResultTlv(body, kQmiResultFailure, kQmiErrMalformedMsg);
            sendQmiResponse(sock, peer, txnId, kServregGetDomainListReq, body);
            return;
        }
        if (tlvType == 0x01) {
            size_t slen = strnlen(reinterpret_cast<const char*>(payload + pos), tlvLen);
            serviceName.assign(reinterpret_cast<const char*>(payload + pos), slen);
            hasServiceName = true;
        } else if (tlvType == 0x10 && tlvLen == 4) {
            domainOffset = static_cast<uint32_t>(payload[pos]) |
                           (static_cast<uint32_t>(payload[pos + 1]) << 8) |
                           (static_cast<uint32_t>(payload[pos + 2]) << 16) |
                           (static_cast<uint32_t>(payload[pos + 3]) << 24);
        }
        pos += tlvLen;
    }

    if (!hasServiceName) {
        std::vector<uint8_t> body;
        appendResultTlv(body, kQmiResultFailure, kQmiErrMalformedMsg);
        sendQmiResponse(sock, peer, txnId, kServregGetDomainListReq, body);
        return;
    }

    if (services.empty()) {
        loadMappings(services);
    }

    std::vector<uint8_t> body;
    appendResultTlv(body, kQmiResultSuccess, kQmiErrNone);

    auto it = services.find(serviceName);
    if (it == services.end() || it->second.empty()) {
        std::vector<uint8_t> u16;
        appendLe16(u16, 0);
        appendTlv(body, 0x10, u16);  // total_domains = 0
        u16.clear();
        appendLe16(u16, 1);
        appendTlv(body, 0x11, u16);  // db_rev_count = 1
        sendQmiResponse(sock, peer, txnId, kServregGetDomainListReq, body);
        return;
    }

    const auto& entries = it->second;
    uint16_t total = static_cast<uint16_t>(
            std::min<size_t>(entries.size(), std::numeric_limits<uint16_t>::max()));

    std::vector<uint8_t> u16;
    appendLe16(u16, total);
    appendTlv(body, 0x10, u16);
    u16.clear();
    appendLe16(u16, 1);
    appendTlv(body, 0x11, u16);

    if (domainOffset < entries.size()) {
        size_t count = std::min(entries.size() - domainOffset, kServregDomainListPageMax);
        std::vector<uint8_t> listVal;
        listVal.push_back(static_cast<uint8_t>(count));
        for (size_t i = 0; i < count; ++i) {
            const DomainEntry& e = entries[domainOffset + i];
            uint8_t nlen = static_cast<uint8_t>(std::min(e.name.size(), kServregNameMaxLen));
            listVal.push_back(nlen);
            listVal.insert(listVal.end(), e.name.data(), e.name.data() + nlen);
            appendLe32(listVal, e.instance);
            listVal.push_back(e.service_data_valid);
            appendLe32(listVal, e.service_data);
        }
        appendTlv(body, 0x12, listVal);
    }

    sendQmiResponse(sock, peer, txnId, kServregGetDomainListReq, body);
}

}  // namespace

int main() {
    android::base::InitLogging(nullptr, android::base::LogdLogger(android::base::SYSTEM));

    signal(SIGINT, handleSignal);
    signal(SIGTERM, handleSignal);
    signal(SIGHUP, handleSignal);

    int sock = socket(AF_QIPCRTR, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (sock < 0) {
        PLOG(ERROR) << "Failed to create AF_QIPCRTR socket";
        return 1;
    }

    struct sockaddr_qrtr selfSq = {};
    socklen_t slen = sizeof(selfSq);
    if (getsockname(sock, reinterpret_cast<struct sockaddr*>(&selfSq), &slen) < 0) {
        PLOG(ERROR) << "getsockname failed before bind on QRTR socket";
        close(sock);
        return 1;
    }

    // Kernel qrtr_bind() requires sq_node == local node id; sq_port=0 requests an ephemeral port.
    selfSq.sq_family = AF_QIPCRTR;
    selfSq.sq_port = 0;
    if (bind(sock, reinterpret_cast<const struct sockaddr*>(&selfSq), sizeof(selfSq)) < 0) {
        PLOG(ERROR) << "Failed to bind AF_QIPCRTR socket";
        close(sock);
        return 1;
    }

    slen = sizeof(selfSq);
    if (getsockname(sock, reinterpret_cast<struct sockaddr*>(&selfSq), &slen) < 0) {
        PLOG(ERROR) << "getsockname failed on QRTR socket";
        close(sock);
        return 1;
    }

    ServiceMap services;
    loadMappings(services);

    if (!registerQrtrServer(sock, selfSq)) {
        close(sock);
        return 1;
    }

    LOG(INFO) << "pd-mapper listening on QRTR node=" << selfSq.sq_node << " port=" << selfSq.sq_port;

    std::vector<uint8_t> buf(4096);
    while (g_running) {
        if (g_reload) {
            g_reload = 0;
            loadMappings(services);
        }

        struct pollfd pfd = {.fd = sock, .events = POLLIN, .revents = 0};
        int pr = poll(&pfd, 1, -1);
        if (pr < 0) {
            if (errno == EINTR) {
                continue;
            }
            PLOG(ERROR) << "poll failed";
            break;
        }
        if ((pfd.revents & POLLIN) == 0) {
            continue;
        }

        struct sockaddr_qrtr peer = {};
        socklen_t peerLen = sizeof(peer);
        ssize_t n = recvfrom(sock, buf.data(), buf.size(), 0,
                             reinterpret_cast<struct sockaddr*>(&peer), &peerLen);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN) {
                continue;
            }
            PLOG(WARNING) << "recvfrom failed";
            continue;
        }

        if (peer.sq_port == QRTR_PORT_CTRL) {
            continue;
        }

        if (static_cast<size_t>(n) < sizeof(QmiHeader)) {
            continue;
        }

        QmiHeader hdr{};
        memcpy(&hdr, buf.data(), sizeof(hdr));
        uint16_t txnId = le16toh(hdr.txn_id);
        uint16_t msgId = le16toh(hdr.msg_id);
        uint16_t msgLen = le16toh(hdr.msg_len);

        if (hdr.type != kQmiRequest ||
            sizeof(QmiHeader) + msgLen > static_cast<size_t>(n)) {
            continue;
        }

        const uint8_t* payload = buf.data() + sizeof(QmiHeader);
        if (msgId == kServregGetDomainListReq) {
            handleGetDomainList(sock, peer, txnId, payload, msgLen, services);
        } else {
            std::vector<uint8_t> body;
            appendResultTlv(body, kQmiResultFailure, kQmiErrNotSupported);
            sendQmiResponse(sock, peer, txnId, msgId, body);
        }
    }

    close(sock);
    return 0;
}
