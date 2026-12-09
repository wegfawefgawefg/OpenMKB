// UdpSocket over the rig's fake wire (fake_net.hpp). One FakeNet for the process: the rig is one
// thread and owns it.
#include "fake_net.hpp"

#include <algorithm>

FakeNet& fake_net() {
    static FakeNet net;
    return net;
}

namespace {

FakeLine line_of(FakeNet& net, std::uint16_t port) {
    const auto found = net.lines.find(port);
    return found == net.lines.end() ? FakeLine{0, 0, 0, 0, 0, 0} : found->second;
}

float chance(FakeNet& net) {
    return std::uniform_real_distribution<float>(0, 1)(net.random);
}

// a packet from one port to another: both ends' lines add up
void carry(FakeNet& net, std::uint16_t from, std::uint16_t to, const std::vector<std::uint8_t>& bytes) {
    const FakeLine a = line_of(net, from), b = line_of(net, to);
    const std::uint32_t key = static_cast<std::uint32_t>(from) << 16 | to;
    FakeTraffic& traffic = net.traffic[key];
    traffic.bytes += bytes.size() + 28;
    traffic.packets += 1;
    int& burst = net.burst_left[from];
    const float loss = 1 - (1 - a.loss) * (1 - b.loss);
    if (burst > 0 || net.cut[key]) {
        burst = std::max(burst - (net.cut[key] ? 0 : 1), 0);
        traffic.dropped += 1;
        return;
    }
    if (chance(net) < loss) {
        if (chance(net) < std::max(a.burst, b.burst)) {
            burst = 10;
        }
        traffic.dropped += 1;
        return;
    }
    // the slower end's cap, as a queue
    const int cap = a.bytes_per_second == 0   ? b.bytes_per_second
                    : b.bytes_per_second == 0 ? a.bytes_per_second
                                              : std::min(a.bytes_per_second, b.bytes_per_second);
    std::uint64_t leaves = net.now_ms;
    if (cap > 0) {
        std::uint64_t& free = net.line_free_ms[key];
        free = std::max(free, net.now_ms);
        if (free > net.now_ms + 1000) {
            traffic.dropped += 1;
            return;
        }
        free += (bytes.size() + 28) * 1000 / static_cast<std::uint64_t>(cap);
        leaves = free;
    }
    const int copies = chance(net) < std::max(a.duplicate, b.duplicate) ? 2 : 1;
    for (int copy = 0; copy < copies; ++copy) {
        const int jitter = a.jitter_ms + b.jitter_ms;
        const int extra = jitter > 0 ? std::uniform_int_distribution<int>(0, jitter)(net.random) : 0;
        const std::uint64_t at = leaves + static_cast<std::uint64_t>(a.latency_ms + b.latency_ms + extra);
        net.inbox[to].insert({at, FakePacket{{fake_address, from, false}, bytes}});
    }
}

} // namespace

UdpSocket::~UdpSocket() { close(); }

bool UdpSocket::open(std::uint16_t port, std::string& error) {
    close();
    FakeNet& net = fake_net();
    if (port == 0) {
        while (net.open[net.next_port]) {
            ++net.next_port;
        }
        port = net.next_port++;
    }
    if (net.open[port]) {
        error = "bind: port taken";
        return false;
    }
    net.open[port] = true;
    net.inbox[port].clear();
    handle_ = port;
    bound_port_ = port;
    return true;
}

void UdpSocket::close() {
    if (handle_ == 0) {
        return;
    }
    FakeNet& net = fake_net();
    net.open[static_cast<std::uint16_t>(handle_)] = false;
    net.inbox[static_cast<std::uint16_t>(handle_)].clear();
    handle_ = 0;
    bound_port_ = 0;
}

bool UdpSocket::send(NetEndpoint to, std::span<const std::uint8_t> bytes, std::string& error) {
    if (handle_ == 0 || to.relayed || bytes.size() > 1400) {
        error = "Socket closed or packet too large";
        return false;
    }
    FakeNet& net = fake_net();
    if (to.address != fake_address || !net.open[to.port]) {
        return true; // nobody there: gone, like UDP
    }
    carry(net, static_cast<std::uint16_t>(handle_), to.port, std::vector<std::uint8_t>(bytes.begin(), bytes.end()));
    return true;
}

bool UdpSocket::poll(Datagram& packet, std::string& error) {
    if (handle_ == 0) {
        error = "Socket closed";
        return false;
    }
    FakeNet& net = fake_net();
    auto& inbox = net.inbox[static_cast<std::uint16_t>(handle_)];
    if (inbox.empty() || inbox.begin()->first > net.now_ms) {
        return false;
    }
    packet.from = inbox.begin()->second.from;
    packet.bytes = std::move(inbox.begin()->second.bytes);
    inbox.erase(inbox.begin());
    return true;
}

bool resolve_endpoint(const std::string&, std::uint16_t port, NetEndpoint& endpoint, std::string&) {
    endpoint = {fake_address, port, false};
    return true;
}

std::string endpoint_text(NetEndpoint endpoint) {
    return "fake:" + std::to_string(endpoint.port);
}
