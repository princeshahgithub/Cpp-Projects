// #2
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <map>
#include <queue>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

enum class Role { Follower, Candidate, Leader };
enum class MessageKind { RequestVote, VoteReply, AppendEntries, AppendReply };
enum class EventKind { ElectionTimeout, HeartbeatTick, Deliver };

struct LogEntry {
    int term = 0;
    std::string key;
    std::string value;
    bool noop = false;
};

bool sameEntry(const LogEntry& a, const LogEntry& b) {
    return a.term == b.term && a.key == b.key && a.value == b.value && a.noop == b.noop;
}

struct Message {
    MessageKind kind = MessageKind::RequestVote;
    int from = -1;
    int to = -1;
    int term = 0;
    int lastLogIndex = -1;
    int lastLogTerm = 0;
    bool granted = false;
    int prevLogIndex = -1;
    int prevLogTerm = 0;
    std::vector<LogEntry> entries;
    int leaderCommit = -1;
    bool success = false;
    int matchIndex = -1;
    int conflictIndex = -1;
};

struct Event {
    long long time = 0;
    long long order = 0;
    EventKind kind = EventKind::ElectionTimeout;
    int node = -1;
    long long generation = 0;
    Message message;
};

struct EventLater {
    bool operator()(const Event& a, const Event& b) const {
        if (a.time != b.time) {
            return a.time > b.time;
        }
        return a.order > b.order;
    }
};

struct Node {
    int id = 0;
    bool alive = true;
    Role role = Role::Follower;
    int currentTerm = 0;
    int votedFor = -1;
    std::vector<LogEntry> log;
    int commitIndex = -1;
    int lastApplied = -1;
    std::map<std::string, std::string> kv;
    int leaderId = -1;
    std::set<int> votes;
    std::vector<int> nextIndex;
    std::vector<int> matchIndex;
    long long electionGeneration = 0;
    long long heartbeatGeneration = 0;
};

struct Metrics {
    long long electionsStarted = 0;
    long long leadersElected = 0;
    long long messagesSent = 0;
    long long messagesDelivered = 0;
    long long messagesDropped = 0;
    long long commandsSubmitted = 0;
    long long commandsCommitted = 0;
    long long totalCommitLatencyMs = 0;
    long long invariantChecks = 0;
};

class Simulator {
public:
    Simulator(int nodeCount, std::uint64_t seed, double lossRate, bool trace)
        : rng_(seed), lossRate_(lossRate), trace_(trace) {
        nodes_.resize(static_cast<std::size_t>(nodeCount));
        group_.assign(static_cast<std::size_t>(nodeCount), 0);
        for (int i = 0; i < nodeCount; ++i) {
            nodes_[static_cast<std::size_t>(i)].id = i;
            nodes_[static_cast<std::size_t>(i)].nextIndex.assign(static_cast<std::size_t>(nodeCount), 0);
            nodes_[static_cast<std::size_t>(i)].matchIndex.assign(static_cast<std::size_t>(nodeCount), -1);
            resetElectionTimer(i);
        }
    }

    long long now() const { return now_; }
    const std::vector<Node>& nodes() const { return nodes_; }
    const Metrics& metrics() const { return metrics_; }
    const std::vector<std::string>& violations() const { return violations_; }
    const std::vector<std::string>& traceLines() const { return traceLines_; }
    int committedCount() const { return static_cast<int>(committed_.size()); }

    void runUntil(long long target) {
        while (!events_.empty() && events_.top().time <= target) {
            Event event = events_.top();
            events_.pop();
            now_ = event.time;
            if (event.kind == EventKind::ElectionTimeout) {
                onElectionTimeout(event.node, event.generation);
            } else if (event.kind == EventKind::HeartbeatTick) {
                onHeartbeatTick(event.node, event.generation);
            } else {
                deliver(event.message);
            }
            checkInvariants();
        }
        now_ = target;
    }

    int currentLeader() const {
        int found = -1;
        int bestTerm = -1;
        for (const Node& node : nodes_) {
            if (node.alive && node.role == Role::Leader && node.currentTerm > bestTerm) {
                bestTerm = node.currentTerm;
                found = node.id;
            }
        }
        return found;
    }

    int leaderCount() const {
        int count = 0;
        for (const Node& node : nodes_) {
            if (node.alive && node.role == Role::Leader) {
                ++count;
            }
        }
        return count;
    }

    bool submitCommand(const std::string& key, const std::string& value) {
        int leader = currentLeader();
        if (leader < 0) {
            return false;
        }
        return submitTo(leader, key, value);
    }

    bool submitTo(int leaderId, const std::string& key, const std::string& value) {
        Node& leader = nodes_[static_cast<std::size_t>(leaderId)];
        if (!leader.alive || leader.role != Role::Leader) {
            return false;
        }
        LogEntry entry;
        entry.term = leader.currentTerm;
        entry.key = key;
        entry.value = value;
        leader.log.push_back(entry);
        int index = static_cast<int>(leader.log.size()) - 1;
        leader.matchIndex[static_cast<std::size_t>(leaderId)] = index;
        submitTimes_[index] = now_;
        ++metrics_.commandsSubmitted;
        trace("t=" + std::to_string(now_) + " client command " + key + "=" + value +
              " accepted by leader " + std::to_string(leaderId) + " at index " + std::to_string(index));
        broadcastAppend(leaderId);
        return true;
    }

    void partition(const std::vector<int>& minority) {
        for (int i = 0; i < static_cast<int>(group_.size()); ++i) {
            group_[static_cast<std::size_t>(i)] = 1;
        }
        for (int id : minority) {
            group_[static_cast<std::size_t>(id)] = 0;
        }
        partitioned_ = true;
        trace("t=" + std::to_string(now_) + " network partitioned, minority size " +
              std::to_string(minority.size()));
    }

    void heal() {
        std::fill(group_.begin(), group_.end(), 0);
        partitioned_ = false;
        trace("t=" + std::to_string(now_) + " network healed");
        int leader = currentLeader();
        if (leader >= 0) {
            broadcastAppend(leader);
        }
    }

    bool partitioned() const { return partitioned_; }

    void crash(int id) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        node.alive = false;
        trace("t=" + std::to_string(now_) + " node " + std::to_string(id) + " crashed");
    }

    void restart(int id) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        node.alive = true;
        node.role = Role::Follower;
        node.leaderId = -1;
        node.votes.clear();
        node.commitIndex = -1;
        node.lastApplied = -1;
        node.kv.clear();
        std::fill(node.nextIndex.begin(), node.nextIndex.end(), 0);
        std::fill(node.matchIndex.begin(), node.matchIndex.end(), -1);
        ++node.heartbeatGeneration;
        resetElectionTimer(id);
        trace("t=" + std::to_string(now_) + " node " + std::to_string(id) +
              " restarted with persistent term " + std::to_string(node.currentTerm) +
              " and log size " + std::to_string(node.log.size()));
    }

    bool logsConverged() const {
        const std::vector<LogEntry>& first = nodes_[0].log;
        for (const Node& node : nodes_) {
            if (node.log.size() != first.size()) {
                return false;
            }
            for (std::size_t i = 0; i < first.size(); ++i) {
                if (!sameEntry(node.log[i], first[i])) {
                    return false;
                }
            }
        }
        return true;
    }

    bool allCommitted() const {
        for (const Node& node : nodes_) {
            if (!node.alive) {
                continue;
            }
            if (node.commitIndex != static_cast<int>(node.log.size()) - 1) {
                return false;
            }
        }
        return true;
    }

    bool kvConverged() const {
        for (std::size_t i = 1; i < nodes_.size(); ++i) {
            if (nodes_[i].kv != nodes_[0].kv) {
                return false;
            }
        }
        return true;
    }

private:
    std::vector<Node> nodes_;
    std::vector<int> group_;
    bool partitioned_ = false;
    std::priority_queue<Event, std::vector<Event>, EventLater> events_;
    long long now_ = 0;
    long long order_ = 0;
    std::mt19937_64 rng_;
    double lossRate_ = 0.0;
    bool trace_ = false;
    Metrics metrics_;
    std::vector<std::string> violations_;
    std::vector<std::string> traceLines_;
    std::map<int, int> leaderByTerm_;
    std::map<int, LogEntry> committed_;
    std::map<int, LogEntry> applied_;
    std::map<int, long long> submitTimes_;
    std::set<int> latencyRecorded_;

    int majority() const { return static_cast<int>(nodes_.size()) / 2 + 1; }

    void trace(const std::string& line) {
        if (trace_ && traceLines_.size() < 400) {
            traceLines_.push_back(line);
        }
    }

    void schedule(Event event) {
        event.order = order_++;
        events_.push(event);
    }

    long long electionTimeoutMs() {
        std::uniform_int_distribution<long long> dist(150, 300);
        return dist(rng_);
    }

    void resetElectionTimer(int id) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        ++node.electionGeneration;
        Event event;
        event.time = now_ + electionTimeoutMs();
        event.kind = EventKind::ElectionTimeout;
        event.node = id;
        event.generation = node.electionGeneration;
        schedule(event);
    }

    bool canReach(int from, int to) const {
        return group_[static_cast<std::size_t>(from)] == group_[static_cast<std::size_t>(to)];
    }

    void send(const Message& message) {
        ++metrics_.messagesSent;
        if (!canReach(message.from, message.to)) {
            ++metrics_.messagesDropped;
            return;
        }
        std::uniform_real_distribution<double> loss(0.0, 1.0);
        if (loss(rng_) < lossRate_) {
            ++metrics_.messagesDropped;
            return;
        }
        std::uniform_int_distribution<long long> delay(5, 15);
        Event event;
        event.time = now_ + delay(rng_);
        event.kind = EventKind::Deliver;
        event.message = message;
        schedule(event);
    }

    void stepDown(int id, int newTerm) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        if (newTerm > node.currentTerm) {
            node.currentTerm = newTerm;
            node.votedFor = -1;
        }
        if (node.role == Role::Leader) {
            ++node.heartbeatGeneration;
        }
        node.role = Role::Follower;
        node.votes.clear();
    }

    void onElectionTimeout(int id, long long generation) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        if (!node.alive || node.role == Role::Leader || generation != node.electionGeneration) {
            return;
        }
        startElection(id);
    }

    void startElection(int id) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        node.role = Role::Candidate;
        ++node.currentTerm;
        node.votedFor = id;
        node.votes.clear();
        node.votes.insert(id);
        node.leaderId = -1;
        ++metrics_.electionsStarted;
        trace("t=" + std::to_string(now_) + " node " + std::to_string(id) +
              " starts election for term " + std::to_string(node.currentTerm));
        resetElectionTimer(id);
        if (static_cast<int>(node.votes.size()) >= majority()) {
            becomeLeader(id);
            return;
        }
        for (const Node& peer : nodes_) {
            if (peer.id == id) {
                continue;
            }
            Message message;
            message.kind = MessageKind::RequestVote;
            message.from = id;
            message.to = peer.id;
            message.term = node.currentTerm;
            message.lastLogIndex = static_cast<int>(node.log.size()) - 1;
            message.lastLogTerm = node.log.empty() ? 0 : node.log.back().term;
            send(message);
        }
    }

    void becomeLeader(int id) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        node.role = Role::Leader;
        node.leaderId = id;
        ++metrics_.leadersElected;
        auto seen = leaderByTerm_.find(node.currentTerm);
        if (seen != leaderByTerm_.end() && seen->second != id) {
            violations_.push_back("election safety: term " + std::to_string(node.currentTerm) +
                                  " had leaders " + std::to_string(seen->second) + " and " +
                                  std::to_string(id));
        } else {
            leaderByTerm_[node.currentTerm] = id;
        }
        for (const auto& pair : committed_) {
            int index = pair.first;
            if (index >= static_cast<int>(node.log.size()) ||
                !sameEntry(node.log[static_cast<std::size_t>(index)], pair.second)) {
                violations_.push_back("leader completeness: leader " + std::to_string(id) +
                                      " in term " + std::to_string(node.currentTerm) +
                                      " is missing committed index " + std::to_string(index));
            }
        }
        LogEntry noop;
        noop.term = node.currentTerm;
        noop.noop = true;
        node.log.push_back(noop);
        for (std::size_t i = 0; i < nodes_.size(); ++i) {
            node.nextIndex[i] = static_cast<int>(node.log.size()) - 1;
            node.matchIndex[i] = -1;
        }
        node.matchIndex[static_cast<std::size_t>(id)] = static_cast<int>(node.log.size()) - 1;
        trace("t=" + std::to_string(now_) + " node " + std::to_string(id) +
              " becomes leader of term " + std::to_string(node.currentTerm));
        ++node.heartbeatGeneration;
        Event event;
        event.time = now_;
        event.kind = EventKind::HeartbeatTick;
        event.node = id;
        event.generation = node.heartbeatGeneration;
        schedule(event);
    }

    void onHeartbeatTick(int id, long long generation) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        if (!node.alive || node.role != Role::Leader || generation != node.heartbeatGeneration) {
            return;
        }
        broadcastAppend(id);
        Event event;
        event.time = now_ + 50;
        event.kind = EventKind::HeartbeatTick;
        event.node = id;
        event.generation = generation;
        schedule(event);
    }

    void broadcastAppend(int leaderId) {
        for (const Node& peer : nodes_) {
            if (peer.id != leaderId) {
                sendAppend(leaderId, peer.id);
            }
        }
    }

    void sendAppend(int leaderId, int followerId) {
        Node& leader = nodes_[static_cast<std::size_t>(leaderId)];
        int next = leader.nextIndex[static_cast<std::size_t>(followerId)];
        next = std::max(0, std::min(next, static_cast<int>(leader.log.size())));
        Message message;
        message.kind = MessageKind::AppendEntries;
        message.from = leaderId;
        message.to = followerId;
        message.term = leader.currentTerm;
        message.prevLogIndex = next - 1;
        message.prevLogTerm = message.prevLogIndex >= 0
            ? leader.log[static_cast<std::size_t>(message.prevLogIndex)].term
            : 0;
        for (int i = next; i < static_cast<int>(leader.log.size()); ++i) {
            message.entries.push_back(leader.log[static_cast<std::size_t>(i)]);
        }
        message.leaderCommit = leader.commitIndex;
        send(message);
    }

    void applyCommitted(int id) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        while (node.lastApplied < node.commitIndex) {
            ++node.lastApplied;
            const LogEntry& entry = node.log[static_cast<std::size_t>(node.lastApplied)];
            auto seen = applied_.find(node.lastApplied);
            if (seen != applied_.end() && !sameEntry(seen->second, entry)) {
                violations_.push_back("state machine safety: index " +
                                      std::to_string(node.lastApplied) +
                                      " applied with different entries");
            } else {
                applied_[node.lastApplied] = entry;
            }
            if (!entry.noop) {
                node.kv[entry.key] = entry.value;
            }
        }
    }

    void recordCommitted(int id) {
        Node& node = nodes_[static_cast<std::size_t>(id)];
        for (int i = 0; i <= node.commitIndex && i < static_cast<int>(node.log.size()); ++i) {
            const LogEntry& entry = node.log[static_cast<std::size_t>(i)];
            auto seen = committed_.find(i);
            if (seen != committed_.end() && !sameEntry(seen->second, entry)) {
                violations_.push_back("commit safety: index " + std::to_string(i) +
                                      " committed with different entries");
            } else if (seen == committed_.end()) {
                committed_[i] = entry;
                if (!entry.noop) {
                    ++metrics_.commandsCommitted;
                    auto submitted = submitTimes_.find(i);
                    if (submitted != submitTimes_.end() && latencyRecorded_.count(i) == 0) {
                        latencyRecorded_.insert(i);
                        metrics_.totalCommitLatencyMs += now_ - submitted->second;
                    }
                }
            }
        }
    }

    void tryAdvanceCommit(int leaderId) {
        Node& leader = nodes_[static_cast<std::size_t>(leaderId)];
        for (int index = static_cast<int>(leader.log.size()) - 1; index > leader.commitIndex; --index) {
            if (leader.log[static_cast<std::size_t>(index)].term != leader.currentTerm) {
                continue;
            }
            int replicated = 0;
            for (int match : leader.matchIndex) {
                if (match >= index) {
                    ++replicated;
                }
            }
            if (replicated >= majority()) {
                leader.commitIndex = index;
                recordCommitted(leaderId);
                applyCommitted(leaderId);
                trace("t=" + std::to_string(now_) + " leader " + std::to_string(leaderId) +
                      " commits through index " + std::to_string(index));
                broadcastAppend(leaderId);
                return;
            }
        }
    }

    void deliver(const Message& message) {
        Node& node = nodes_[static_cast<std::size_t>(message.to)];
        if (!node.alive) {
            ++metrics_.messagesDropped;
            return;
        }
        ++metrics_.messagesDelivered;
        if (message.kind == MessageKind::RequestVote) {
            onRequestVote(message);
        } else if (message.kind == MessageKind::VoteReply) {
            onVoteReply(message);
        } else if (message.kind == MessageKind::AppendEntries) {
            onAppendEntries(message);
        } else {
            onAppendReply(message);
        }
    }

    void onRequestVote(const Message& message) {
        Node& node = nodes_[static_cast<std::size_t>(message.to)];
        Message reply;
        reply.kind = MessageKind::VoteReply;
        reply.from = message.to;
        reply.to = message.from;
        if (message.term < node.currentTerm) {
            reply.term = node.currentTerm;
            reply.granted = false;
            send(reply);
            return;
        }
        if (message.term > node.currentTerm) {
            stepDown(message.to, message.term);
        }
        int myLastIndex = static_cast<int>(node.log.size()) - 1;
        int myLastTerm = node.log.empty() ? 0 : node.log.back().term;
        bool logOk = message.lastLogTerm > myLastTerm ||
                     (message.lastLogTerm == myLastTerm && message.lastLogIndex >= myLastIndex);
        bool canVote = node.votedFor == -1 || node.votedFor == message.from;
        reply.term = node.currentTerm;
        reply.granted = canVote && logOk;
        if (reply.granted) {
            node.votedFor = message.from;
            resetElectionTimer(message.to);
        }
        send(reply);
    }

    void onVoteReply(const Message& message) {
        Node& node = nodes_[static_cast<std::size_t>(message.to)];
        if (message.term > node.currentTerm) {
            stepDown(message.to, message.term);
            resetElectionTimer(message.to);
            return;
        }
        if (node.role != Role::Candidate || message.term != node.currentTerm || !message.granted) {
            return;
        }
        node.votes.insert(message.from);
        if (static_cast<int>(node.votes.size()) >= majority()) {
            becomeLeader(message.to);
        }
    }

    void onAppendEntries(const Message& message) {
        Node& node = nodes_[static_cast<std::size_t>(message.to)];
        Message reply;
        reply.kind = MessageKind::AppendReply;
        reply.from = message.to;
        reply.to = message.from;
        if (message.term < node.currentTerm) {
            reply.term = node.currentTerm;
            reply.success = false;
            reply.conflictIndex = static_cast<int>(node.log.size());
            send(reply);
            return;
        }
        stepDown(message.to, message.term);
        node.leaderId = message.from;
        resetElectionTimer(message.to);
        bool prevOk = message.prevLogIndex < 0 ||
                      (message.prevLogIndex < static_cast<int>(node.log.size()) &&
                       node.log[static_cast<std::size_t>(message.prevLogIndex)].term ==
                           message.prevLogTerm);
        reply.term = node.currentTerm;
        if (!prevOk) {
            reply.success = false;
            reply.conflictIndex = std::min(message.prevLogIndex,
                                           static_cast<int>(node.log.size()));
            send(reply);
            return;
        }
        int index = message.prevLogIndex + 1;
        for (const LogEntry& entry : message.entries) {
            if (index < static_cast<int>(node.log.size())) {
                if (!sameEntry(node.log[static_cast<std::size_t>(index)], entry)) {
                    node.log.resize(static_cast<std::size_t>(index));
                    node.log.push_back(entry);
                }
            } else {
                node.log.push_back(entry);
            }
            ++index;
        }
        if (message.leaderCommit > node.commitIndex) {
            node.commitIndex = std::min(message.leaderCommit,
                                         static_cast<int>(node.log.size()) - 1);
            recordCommitted(message.to);
            applyCommitted(message.to);
        }
        reply.success = true;
        reply.matchIndex = message.prevLogIndex + static_cast<int>(message.entries.size());
        send(reply);
    }

    void onAppendReply(const Message& message) {
        Node& node = nodes_[static_cast<std::size_t>(message.to)];
        if (message.term > node.currentTerm) {
            stepDown(message.to, message.term);
            resetElectionTimer(message.to);
            return;
        }
        if (node.role != Role::Leader || message.term != node.currentTerm) {
            return;
        }
        int follower = message.from;
        if (message.success) {
            if (message.matchIndex > node.matchIndex[static_cast<std::size_t>(follower)]) {
                node.matchIndex[static_cast<std::size_t>(follower)] = message.matchIndex;
                node.nextIndex[static_cast<std::size_t>(follower)] = message.matchIndex + 1;
                tryAdvanceCommit(message.to);
            }
        } else {
            int next = node.nextIndex[static_cast<std::size_t>(follower)];
            int hinted = message.conflictIndex;
            node.nextIndex[static_cast<std::size_t>(follower)] =
                std::max(0, std::min(next - 1, hinted));
            sendAppend(message.to, follower);
        }
    }

    void checkInvariants() {
        ++metrics_.invariantChecks;
        for (std::size_t a = 0; a < nodes_.size(); ++a) {
            for (std::size_t b = a + 1; b < nodes_.size(); ++b) {
                const std::vector<LogEntry>& left = nodes_[a].log;
                const std::vector<LogEntry>& right = nodes_[b].log;
                std::size_t common = std::min(left.size(), right.size());
                for (std::size_t i = 0; i < common; ++i) {
                    if (left[i].term == right[i].term && !sameEntry(left[i], right[i])) {
                        violations_.push_back("log matching: nodes " + std::to_string(a) +
                                              " and " + std::to_string(b) +
                                              " differ at index " + std::to_string(i) +
                                              " with same term");
                        return;
                    }
                    if (!sameEntry(left[i], right[i])) {
                        break;
                    }
                }
            }
        }
    }
};

struct ScenarioResult {
    std::string name;
    bool passed = false;
    std::string detail;
    Metrics metrics;
    int violations = 0;
    int committed = 0;
};

ScenarioResult finish(const std::string& name, bool passed, const std::string& detail,
                      const Simulator& sim) {
    ScenarioResult result;
    result.name = name;
    result.passed = passed && sim.violations().empty();
    result.detail = detail;
    result.metrics = sim.metrics();
    result.violations = static_cast<int>(sim.violations().size());
    result.committed = sim.committedCount();
    return result;
}

bool waitForLeader(Simulator& sim, long long budgetMs) {
    long long deadline = sim.now() + budgetMs;
    while (sim.now() < deadline) {
        sim.runUntil(sim.now() + 50);
        if (sim.currentLeader() >= 0 && sim.leaderCount() == 1) {
            sim.runUntil(sim.now() + 200);
            return sim.currentLeader() >= 0;
        }
    }
    return sim.currentLeader() >= 0;
}

ScenarioResult scenarioElection(int nodeCount, std::uint64_t seed, bool trace) {
    Simulator sim(nodeCount, seed, 0.0, trace);
    bool elected = waitForLeader(sim, 5000);
    int leader = sim.currentLeader();
    int term = leader >= 0 ? sim.nodes()[static_cast<std::size_t>(leader)].currentTerm : 0;
    bool passed = elected && sim.leaderCount() == 1 && term >= 1;
    return finish("election", passed,
                  "leader=" + std::to_string(leader) + " term=" + std::to_string(term) +
                      " leaders=" + std::to_string(sim.leaderCount()),
                  sim);
}

ScenarioResult scenarioReplication(int nodeCount, std::uint64_t seed, int commands, bool trace) {
    Simulator sim(nodeCount, seed, 0.0, trace);
    bool elected = waitForLeader(sim, 5000);
    int submitted = 0;
    for (int i = 0; i < commands; ++i) {
        if (sim.submitCommand("key" + std::to_string(i), "value" + std::to_string(i * 7))) {
            ++submitted;
        }
        sim.runUntil(sim.now() + 30);
    }
    sim.runUntil(sim.now() + 3000);
    bool valuesOk = true;
    for (const Node& node : sim.nodes()) {
        for (int i = 0; i < commands; ++i) {
            auto found = node.kv.find("key" + std::to_string(i));
            if (found == node.kv.end() || found->second != "value" + std::to_string(i * 7)) {
                valuesOk = false;
            }
        }
    }
    bool passed = elected && submitted == commands && sim.logsConverged() &&
                  sim.allCommitted() && sim.kvConverged() && valuesOk;
    return finish("replication", passed,
                  "submitted=" + std::to_string(submitted) +
                      " logSize=" + std::to_string(sim.nodes()[0].log.size()) +
                      " converged=" + std::string(sim.logsConverged() ? "yes" : "no"),
                  sim);
}

ScenarioResult scenarioPartition(std::uint64_t seed, bool trace) {
    Simulator sim(5, seed, 0.0, trace);
    bool elected = waitForLeader(sim, 5000);
    for (int i = 0; i < 5; ++i) {
        sim.submitCommand("base" + std::to_string(i), "v" + std::to_string(i));
        sim.runUntil(sim.now() + 30);
    }
    sim.runUntil(sim.now() + 2000);
    int oldLeader = sim.currentLeader();
    int partner = (oldLeader + 1) % 5;
    std::vector<int> minority = {oldLeader, partner};
    int minorityCommitBefore = sim.nodes()[static_cast<std::size_t>(oldLeader)].commitIndex;
    sim.partition(minority);
    sim.runUntil(sim.now() + 300);
    int minorityAccepted = 0;
    for (int i = 0; i < 3; ++i) {
        if (sim.submitTo(oldLeader, "minority" + std::to_string(i), "bad")) {
            ++minorityAccepted;
        }
        sim.runUntil(sim.now() + 30);
    }
    bool majorityElected = waitForLeader(sim, 5000);
    int newLeader = sim.currentLeader();
    bool newLeaderInMajority = newLeader >= 0 && newLeader != oldLeader && newLeader != partner;
    for (int i = 0; i < 5; ++i) {
        sim.submitCommand("majority" + std::to_string(i), "good" + std::to_string(i));
        sim.runUntil(sim.now() + 30);
    }
    sim.runUntil(sim.now() + 3000);
    int minorityCommitAfter = sim.nodes()[static_cast<std::size_t>(oldLeader)].commitIndex;
    bool minorityBlocked = minorityCommitAfter == minorityCommitBefore;
    bool majorityCommitted = true;
    for (const Node& node : sim.nodes()) {
        if (node.id == oldLeader || node.id == partner) {
            continue;
        }
        for (int i = 0; i < 5; ++i) {
            auto found = node.kv.find("majority" + std::to_string(i));
            if (found == node.kv.end()) {
                majorityCommitted = false;
            }
        }
        if (node.kv.count("minority0") != 0) {
            majorityCommitted = false;
        }
    }
    sim.heal();
    sim.runUntil(sim.now() + 5000);
    bool healed = sim.logsConverged() && sim.allCommitted() && sim.kvConverged() &&
                  sim.leaderCount() == 1;
    bool minorityOverwritten = sim.nodes()[0].kv.count("minority0") == 0 &&
                               sim.nodes()[0].kv.count("majority4") == 1;
    bool passed = elected && minorityAccepted == 3 && majorityElected && newLeaderInMajority &&
                  minorityBlocked && majorityCommitted && healed && minorityOverwritten;
    return finish("partition", passed,
                  "oldLeader=" + std::to_string(oldLeader) +
                      " newLeader=" + std::to_string(newLeader) +
                      " minorityCommitBefore=" + std::to_string(minorityCommitBefore) +
                      " minorityCommitAfter=" + std::to_string(minorityCommitAfter) +
                      " healed=" + std::string(healed ? "yes" : "no"),
                  sim);
}

ScenarioResult scenarioCrash(std::uint64_t seed, bool trace) {
    Simulator sim(5, seed, 0.0, trace);
    bool elected = waitForLeader(sim, 5000);
    for (int i = 0; i < 10; ++i) {
        sim.submitCommand("durable" + std::to_string(i), "d" + std::to_string(i));
        sim.runUntil(sim.now() + 30);
    }
    sim.runUntil(sim.now() + 2000);
    int oldLeader = sim.currentLeader();
    int committedBefore = sim.committedCount();
    sim.crash(oldLeader);
    bool reelected = waitForLeader(sim, 5000);
    int newLeader = sim.currentLeader();
    for (int i = 0; i < 5; ++i) {
        sim.submitCommand("after" + std::to_string(i), "a" + std::to_string(i));
        sim.runUntil(sim.now() + 30);
    }
    sim.runUntil(sim.now() + 3000);
    bool preservedWhileDown = true;
    for (const Node& node : sim.nodes()) {
        if (node.id == oldLeader) {
            continue;
        }
        for (int i = 0; i < 10; ++i) {
            if (node.kv.count("durable" + std::to_string(i)) == 0) {
                preservedWhileDown = false;
            }
        }
    }
    sim.restart(oldLeader);
    sim.runUntil(sim.now() + 5000);
    bool converged = sim.logsConverged() && sim.allCommitted() && sim.kvConverged();
    bool preservedFinal = sim.nodes()[static_cast<std::size_t>(oldLeader)].kv.size() == 15;
    bool passed = elected && reelected && newLeader != oldLeader && preservedWhileDown &&
                  converged && preservedFinal && sim.committedCount() > committedBefore;
    return finish("crash", passed,
                  "oldLeader=" + std::to_string(oldLeader) +
                      " newLeader=" + std::to_string(newLeader) +
                      " committedBefore=" + std::to_string(committedBefore) +
                      " committedAfter=" + std::to_string(sim.committedCount()) +
                      " converged=" + std::string(converged ? "yes" : "no"),
                  sim);
}

ScenarioResult scenarioStress(std::uint64_t seed, int rounds, bool trace) {
    int totalViolations = 0;
    int convergedRounds = 0;
    long long totalElections = 0;
    long long totalCommitted = 0;
    long long totalDropped = 0;
    Metrics aggregate;
    for (int round = 0; round < rounds; ++round) {
        Simulator sim(5, seed + static_cast<std::uint64_t>(round * 7919), 0.05, trace && round == 0);
        std::mt19937_64 chaos(seed + static_cast<std::uint64_t>(round * 104729));
        waitForLeader(sim, 5000);
        int commandSeq = 0;
        for (int step = 0; step < 40; ++step) {
            std::uniform_int_distribution<int> action(0, 9);
            int choice = action(chaos);
            if (choice <= 4) {
                sim.submitCommand("s" + std::to_string(round) + "k" + std::to_string(commandSeq),
                                  "v" + std::to_string(commandSeq));
                ++commandSeq;
            } else if (choice == 5 && !sim.partitioned()) {
                int leader = sim.currentLeader();
                if (leader >= 0) {
                    sim.partition({leader, (leader + 1) % 5});
                }
            } else if (choice == 6 && sim.partitioned()) {
                sim.heal();
            } else if (choice == 7) {
                std::uniform_int_distribution<int> pick(0, 4);
                int victim = pick(chaos);
                if (sim.nodes()[static_cast<std::size_t>(victim)].alive) {
                    sim.crash(victim);
                }
            } else if (choice == 8) {
                for (const Node& node : sim.nodes()) {
                    if (!node.alive) {
                        sim.restart(node.id);
                        break;
                    }
                }
            }
            sim.runUntil(sim.now() + 250);
        }
        if (sim.partitioned()) {
            sim.heal();
        }
        for (const Node& node : sim.nodes()) {
            if (!node.alive) {
                sim.restart(node.id);
            }
        }
        waitForLeader(sim, 5000);
        sim.submitCommand("final" + std::to_string(round), "done");
        sim.runUntil(sim.now() + 6000);
        totalViolations += static_cast<int>(sim.violations().size());
        totalElections += sim.metrics().leadersElected;
        totalCommitted += sim.metrics().commandsCommitted;
        totalDropped += sim.metrics().messagesDropped;
        aggregate.invariantChecks += sim.metrics().invariantChecks;
        aggregate.messagesSent += sim.metrics().messagesSent;
        aggregate.messagesDelivered += sim.metrics().messagesDelivered;
        aggregate.messagesDropped += sim.metrics().messagesDropped;
        aggregate.electionsStarted += sim.metrics().electionsStarted;
        aggregate.leadersElected += sim.metrics().leadersElected;
        aggregate.commandsSubmitted += sim.metrics().commandsSubmitted;
        aggregate.commandsCommitted += sim.metrics().commandsCommitted;
        aggregate.totalCommitLatencyMs += sim.metrics().totalCommitLatencyMs;
        bool roundOk = sim.logsConverged() && sim.allCommitted() && sim.kvConverged() &&
                       sim.leaderCount() == 1 &&
                       sim.nodes()[0].kv.count("final" + std::to_string(round)) == 1;
        if (roundOk) {
            ++convergedRounds;
        }
    }
    ScenarioResult result;
    result.name = "stress";
    result.passed = totalViolations == 0 && convergedRounds == rounds;
    result.detail = "rounds=" + std::to_string(rounds) +
                    " converged=" + std::to_string(convergedRounds) +
                    " leadersElected=" + std::to_string(totalElections) +
                    " commandsCommitted=" + std::to_string(totalCommitted) +
                    " dropped=" + std::to_string(totalDropped);
    result.metrics = aggregate;
    result.violations = totalViolations;
    result.committed = static_cast<int>(totalCommitted);
    return result;
}

void printResult(const ScenarioResult& result) {
    double avgLatency = result.metrics.commandsCommitted > 0
        ? static_cast<double>(result.metrics.totalCommitLatencyMs) /
              static_cast<double>(result.metrics.commandsCommitted)
        : 0.0;
    std::cout << (result.passed ? "PASS " : "FAIL ") << result.name << " " << result.detail
              << " violations=" << result.violations
              << " invariantChecks=" << result.metrics.invariantChecks
              << " elections=" << result.metrics.electionsStarted
              << " messages=" << result.metrics.messagesDelivered << "/"
              << result.metrics.messagesSent
              << " dropped=" << result.metrics.messagesDropped
              << " avgCommitLatencyMs=" << avgLatency << "\n";
}

void printUsage() {
    std::cout << "Usage: raft [--scenario election|replication|partition|crash|stress|selftest|all]"
                 " [--nodes 3..9] [--seed N] [--commands N] [--rounds N] [--trace]\n";
}

bool parseLongLong(const std::string& text, long long& value) {
    try {
        std::size_t used = 0;
        value = std::stoll(text, &used);
        return used == text.size();
    } catch (...) {
        return false;
    }
}

}

int main(int argc, char* argv[]) {
    std::string scenario = "all";
    long long nodes = 5;
    long long seed = 42;
    long long commands = 20;
    long long rounds = 30;
    bool trace = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto needValue = [&](const std::string& flag, std::string& value) {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << flag << "\n";
                return false;
            }
            value = argv[++i];
            return true;
        };
        if (arg == "--help") {
            printUsage();
            return 0;
        }
        if (arg == "--trace") {
            trace = true;
        } else if (arg == "--scenario") {
            if (!needValue(arg, scenario)) {
                return 2;
            }
        } else if (arg == "--nodes" || arg == "--seed" || arg == "--commands" ||
                   arg == "--rounds") {
            std::string text;
            if (!needValue(arg, text)) {
                return 2;
            }
            long long value = 0;
            if (!parseLongLong(text, value)) {
                std::cerr << "Invalid integer for " << arg << ": " << text << "\n";
                return 2;
            }
            if (arg == "--nodes") {
                nodes = value;
            } else if (arg == "--seed") {
                seed = value;
            } else if (arg == "--commands") {
                commands = value;
            } else {
                rounds = value;
            }
        } else {
            std::cerr << "Unknown argument: " << arg << "\n";
            printUsage();
            return 2;
        }
    }
    const std::set<std::string> known = {"election", "replication", "partition", "crash",
                                         "stress", "selftest", "all"};
    if (known.count(scenario) == 0) {
        std::cerr << "Unknown scenario: " << scenario << "\n";
        printUsage();
        return 2;
    }
    if (nodes < 3 || nodes > 9) {
        std::cerr << "Nodes must be between 3 and 9, got " << nodes << "\n";
        return 2;
    }
    if (seed < 0) {
        std::cerr << "Seed must be non-negative, got " << seed << "\n";
        return 2;
    }
    if (commands < 1 || commands > 1000) {
        std::cerr << "Commands must be between 1 and 1000, got " << commands << "\n";
        return 2;
    }
    if (rounds < 1 || rounds > 500) {
        std::cerr << "Rounds must be between 1 and 500, got " << rounds << "\n";
        return 2;
    }
    std::vector<ScenarioResult> results;
    auto useed = static_cast<std::uint64_t>(seed);
    if (scenario == "election" || scenario == "selftest" || scenario == "all") {
        results.push_back(scenarioElection(static_cast<int>(nodes), useed, trace));
    }
    if (scenario == "replication" || scenario == "selftest" || scenario == "all") {
        results.push_back(scenarioReplication(static_cast<int>(nodes), useed + 1,
                                              static_cast<int>(commands), trace));
    }
    if (scenario == "partition" || scenario == "selftest" || scenario == "all") {
        results.push_back(scenarioPartition(useed + 2, trace));
    }
    if (scenario == "crash" || scenario == "selftest" || scenario == "all") {
        results.push_back(scenarioCrash(useed + 3, trace));
    }
    if (scenario == "stress" || scenario == "selftest" || scenario == "all") {
        results.push_back(scenarioStress(useed + 4, static_cast<int>(rounds), trace));
    }
    bool allPassed = true;
    for (const ScenarioResult& result : results) {
        printResult(result);
        allPassed = allPassed && result.passed;
    }
    if (trace) {
        Simulator demo(5, useed, 0.0, true);
        waitForLeader(demo, 5000);
        demo.submitCommand("color", "blue");
        demo.runUntil(demo.now() + 1000);
        std::cout << "Event trace:\n";
        for (const std::string& line : demo.traceLines()) {
            std::cout << line << "\n";
        }
    }
    std::cout << (allPassed ? "All scenarios passed with zero invariant violations.\n"
                            : "Some scenarios failed.\n");
    return allPassed ? 0 : 1;
}
