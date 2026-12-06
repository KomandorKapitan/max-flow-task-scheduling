// Cheapest research team for a set of scheduled tasks.
//
// Every department lists its researchers in a fixed order and a team takes
// the first few researchers of each department. The program finds the
// cheapest team that can staff all tasks. Whether a team can do it is decided
// with a maximum flow (Ford-Fulkerson) in a network
//
//   source -> researcher -> day -> hour -> task -> (group ->) sink

#include <algorithm>
#include <cstddef>
#include <iostream>
#include <map>
#include <string>
#include <vector>

struct Researcher {
    std::string name;
    int cost = 0;
    int totalHours = 0;  // hours the researcher can work in total
    int dailyHours = 0;  // hours the researcher can work in one day
};

struct Department {
    std::string name;
    std::vector<Researcher> researchers;
};

struct Task {
    int day = 0;
    int hour = 0;
    int minPeople = 0;
    int maxPeople = 0;
};

struct TaskGroup {
    std::string name;
    int totalHours = 0;  // person-hours the whole group needs, exactly
    std::vector<Task> tasks;
};

// A team takes the first counts[d] researchers of department d.
struct Team {
    std::vector<int> counts;
    int cost = 0;
    int availableHours = 0;
};

struct Assignment {
    int group = 0;
    int task = 0;
};

class FlowNetwork {
public:
    int addNode() {
        adjacency.emplace_back();
        return static_cast<int>(adjacency.size()) - 1;
    }

    // Adds an edge together with its residual twin. Returns the edge's index
    // in the adjacency list of `from`.
    int addEdge(int from, int to, int capacity) {
        int index = static_cast<int>(adjacency[from].size());
        int twin = static_cast<int>(adjacency[to].size());
        adjacency[from].push_back({to, capacity, 0, twin});
        adjacency[to].push_back({from, 0, 0, index});
        return index;
    }

    int flowOn(int from, int edgeIndex) const {
        return adjacency[from][edgeIndex].flow;
    }

    // Ford-Fulkerson: keeps pushing flow along augmenting paths found by a
    // depth-first search in the residual network until none is left.
    int maxFlow(int source, int sink) {
        int total = 0;
        while (true) {
            visited.assign(adjacency.size(), false);
            int pushed = augment(source, sink, Unbounded);
            if (pushed == 0) {
                return total;
            }
            total += pushed;
        }
    }

private:
    struct Edge {
        int to;
        int capacity;
        int flow;
        int twin;  // index of the residual twin in adjacency[to]
    };

    static constexpr int Unbounded = 1 << 30;

    std::vector<std::vector<Edge>> adjacency;
    std::vector<bool> visited;

    int augment(int node, int sink, int bottleneck) {
        if (node == sink) {
            return bottleneck;
        }
        visited[node] = true;
        for (Edge& edge : adjacency[node]) {
            int residual = edge.capacity - edge.flow;
            if (residual > 0 && !visited[edge.to]) {
                int pushed = augment(edge.to, sink, std::min(bottleneck, residual));
                if (pushed > 0) {
                    edge.flow += pushed;
                    adjacency[edge.to][edge.twin].flow -= pushed;
                    return pushed;
                }
            }
        }
        return 0;
    }
};

// Tasks grouped by day and hour: schedule[day][hour] lists (group, task).
using TimeTable = std::map<int, std::map<int, std::vector<Assignment>>>;

static std::vector<const Researcher*> teamMembers(const std::vector<Department>& departments,
                                                  const Team& team) {
    std::vector<const Researcher*> members;
    for (std::size_t d = 0; d < departments.size(); d++) {
        for (int r = 0; r < team.counts[d]; r++) {
            members.push_back(&departments[d].researchers[r]);
        }
    }
    return members;
}

// Tries to staff all tasks with the given team. On success fills `work` with
// the tasks assigned to each team member, in the order of teamMembers().
static bool staffTasks(const std::vector<const Researcher*>& members,
                       const std::vector<TaskGroup>& groups, const TimeTable& timeTable,
                       int requiredHours, std::vector<std::vector<Assignment>>& work) {
    FlowNetwork network;
    int source = network.addNode();
    int sink = network.addNode();

    // Each task sends its mandatory people straight to the sink. The optional
    // ones go through the group node, which limits them to what the group
    // still needs on top of the mandatory hours.
    std::vector<std::vector<int>> taskNodes(groups.size());
    for (std::size_t g = 0; g < groups.size(); g++) {
        int mandatoryHours = 0;
        for (const Task& task : groups[g].tasks) {
            mandatoryHours += task.minPeople;
        }
        if (mandatoryHours > groups[g].totalHours) {
            return false;
        }
        int groupNode = network.addNode();
        network.addEdge(groupNode, sink, groups[g].totalHours - mandatoryHours);
        for (const Task& task : groups[g].tasks) {
            int taskNode = network.addNode();
            network.addEdge(taskNode, sink, task.minPeople);
            network.addEdge(taskNode, groupNode, task.maxPeople - task.minPeople);
            taskNodes[g].push_back(taskNode);
        }
    }

    // One unit of flow through an hour node is one hour of work, so nobody
    // does two tasks at the same time.
    struct Slot {
        std::size_t member;
        Assignment assignment;
        int hourNode;
        int edgeIndex;
    };
    std::vector<Slot> slots;
    for (std::size_t m = 0; m < members.size(); m++) {
        int memberNode = network.addNode();
        network.addEdge(source, memberNode, members[m]->totalHours);
        for (const auto& day : timeTable) {
            int dayNode = network.addNode();
            network.addEdge(memberNode, dayNode, members[m]->dailyHours);
            for (const auto& hour : day.second) {
                int hourNode = network.addNode();
                network.addEdge(dayNode, hourNode, 1);
                for (const Assignment& assignment : hour.second) {
                    int taskNode = taskNodes[assignment.group][assignment.task];
                    int edgeIndex = network.addEdge(hourNode, taskNode, 1);
                    slots.push_back({m, assignment, hourNode, edgeIndex});
                }
            }
        }
    }

    if (network.maxFlow(source, sink) != requiredHours) {
        return false;
    }

    work.assign(members.size(), {});
    for (const Slot& slot : slots) {
        if (network.flowOn(slot.hourNode, slot.edgeIndex) == 1) {
            work[slot.member].push_back(slot.assignment);
        }
    }
    return true;
}

// Lists every team (every combination of prefix lengths), cheapest first.
static std::vector<Team> listTeams(const std::vector<Department>& departments) {
    std::vector<Team> teams;
    std::vector<int> counts(departments.size(), 0);
    while (true) {
        Team team;
        team.counts = counts;
        for (std::size_t d = 0; d < departments.size(); d++) {
            for (int r = 0; r < counts[d]; r++) {
                team.cost += departments[d].researchers[r].cost;
                team.availableHours += departments[d].researchers[r].totalHours;
            }
        }
        teams.push_back(team);

        // Advance the counters like an odometer.
        std::size_t d = 0;
        while (d < departments.size() &&
               counts[d] == static_cast<int>(departments[d].researchers.size())) {
            counts[d] = 0;
            d++;
        }
        if (d == departments.size()) {
            break;
        }
        counts[d]++;
    }
    std::stable_sort(teams.begin(), teams.end(),
                     [](const Team& a, const Team& b) { return a.cost < b.cost; });
    return teams;
}

static bool readInput(std::vector<Department>& departments, std::vector<TaskGroup>& groups) {
    int departmentCount;
    if (!(std::cin >> departmentCount) || departmentCount < 0) {
        return false;
    }
    departments.resize(departmentCount);
    for (Department& department : departments) {
        int researcherCount;
        if (!(std::cin >> department.name >> researcherCount) || researcherCount < 0) {
            return false;
        }
        department.researchers.resize(researcherCount);
        for (Researcher& researcher : department.researchers) {
            if (!(std::cin >> researcher.name >> researcher.cost >> researcher.totalHours >>
                  researcher.dailyHours) ||
                researcher.cost < 0 || researcher.totalHours < 0 || researcher.dailyHours < 0) {
                return false;
            }
        }
    }

    int groupCount;
    if (!(std::cin >> groupCount) || groupCount < 0) {
        return false;
    }
    groups.resize(groupCount);
    for (TaskGroup& group : groups) {
        int taskCount;
        if (!(std::cin >> group.name >> taskCount >> group.totalHours) || taskCount < 0 ||
            group.totalHours < 0) {
            return false;
        }
        group.tasks.resize(taskCount);
        for (Task& task : group.tasks) {
            if (!(std::cin >> task.day >> task.hour >> task.minPeople >> task.maxPeople) ||
                task.minPeople < 0 || task.maxPeople < task.minPeople) {
                return false;
            }
        }
    }
    return true;
}

int main() {
    int outputMode;
    std::vector<Department> departments;
    std::vector<TaskGroup> groups;
    if (!(std::cin >> outputMode) || (outputMode != 1 && outputMode != 2) ||
        !readInput(departments, groups)) {
        std::cerr << "Invalid input\n";
        return 1;
    }

    TimeTable timeTable;
    int requiredHours = 0;
    for (std::size_t g = 0; g < groups.size(); g++) {
        requiredHours += groups[g].totalHours;
        for (std::size_t t = 0; t < groups[g].tasks.size(); t++) {
            const Task& task = groups[g].tasks[t];
            timeTable[task.day][task.hour].push_back({static_cast<int>(g), static_cast<int>(t)});
        }
    }

    for (const Team& team : listTeams(departments)) {
        if (team.availableHours < requiredHours) {
            continue;
        }
        std::vector<const Researcher*> members = teamMembers(departments, team);
        std::vector<std::vector<Assignment>> work;
        if (!staffTasks(members, groups, timeTable, requiredHours, work)) {
            continue;
        }

        std::cout << team.cost << '\n';
        std::size_t member = 0;
        for (std::size_t d = 0; d < departments.size(); d++) {
            if (team.counts[d] == 0) {
                continue;
            }
            std::cout << departments[d].name << ' ' << team.counts[d] << '\n';
            for (int r = 0; r < team.counts[d]; r++, member++) {
                if (outputMode != 2) {
                    continue;
                }
                std::cout << members[member]->name << ' ' << work[member].size() << '\n';
                for (const Assignment& assignment : work[member]) {
                    const Task& task = groups[assignment.group].tasks[assignment.task];
                    std::cout << groups[assignment.group].name << ' ' << task.day << ' '
                              << task.hour << '\n';
                }
            }
        }
        return 0;
    }

    std::cout << "NO\n";
    return 0;
}
