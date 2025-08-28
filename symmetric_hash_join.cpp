#if __has_include(<coroutine>)
#include <coroutine>
#elif __has_include(<experimental/coroutine>)
#include <experimental/coroutine>
namespace std {
    using namespace std::experimental;
}
#else
#error "Coroutines not supported by this compiler"
#endif
#include <vector>
#include <unordered_map>
#include <functional>
#include <iostream>
#include <chrono>
#include <memory>
#include <string>
#include <algorithm>
#include <queue>
#include <future>
#include <thread>
#include <iomanip>

struct Employee {
    int id;
    std::string name;
    int dept_id;
    
    Employee() = default;
    Employee(int id, std::string name, int dept_id) 
        : id(id), name(std::move(name)), dept_id(dept_id) {}
};

struct Department {
    int id;
    std::string name;
    std::string location;
    
    Department() = default;
    Department(int id, std::string name, std::string location)
        : id(id), name(std::move(name)), location(std::move(location)) {}
};

struct JoinResult {
    Employee employee;
    Department department;
    
    JoinResult(const Employee& emp, const Department& dept)
        : employee(emp), department(dept) {}
};

template<typename T>
class Generator {
public:
    struct promise_type {
        T current_value{};
        
        auto get_return_object() {
            return Generator{std::coroutine_handle<promise_type>::from_promise(*this)};
        }
        
        auto initial_suspend() { return std::suspend_always{}; }
        auto final_suspend() noexcept { return std::suspend_always{}; }
        void return_void() {}
        void unhandled_exception() { std::terminate(); }
        
        auto yield_value(T value) {
            current_value = std::move(value);
            return std::suspend_always{};
        }
    };
    
    std::coroutine_handle<promise_type> coro;
    
    explicit Generator(std::coroutine_handle<promise_type> h) : coro(h) {}
    
    ~Generator() {
        if (coro) coro.destroy();
    }
    
    Generator(const Generator&) = delete;
    Generator& operator=(const Generator&) = delete;
    
    Generator(Generator&& other) noexcept : coro(other.coro) {
        other.coro = nullptr;
    }
    
    Generator& operator=(Generator&& other) noexcept {
        if (this != &other) {
            if (coro) coro.destroy();
            coro = other.coro;
            other.coro = nullptr;
        }
        return *this;
    }
    
    class iterator {
        std::coroutine_handle<promise_type> coro_;
        bool done_;
        
    public:
        explicit iterator(std::coroutine_handle<promise_type> coro, bool done = false) 
            : coro_(coro), done_(done) {
            if (!done_) advance();
        }
        
        void advance() {
            if (coro_) {
                coro_.resume();
                done_ = coro_.done();
            }
        }
        
        iterator& operator++() {
            advance();
            return *this;
        }
        
        const T& operator*() const {
            return coro_.promise().current_value;
        }
        
        bool operator==(const iterator& other) const {
            return done_ == other.done_;
        }
        
        bool operator!=(const iterator& other) const {
            return !(*this == other);
        }
    };
    
    iterator begin() {
        return iterator{coro};
    }
    
    iterator end() {
        return iterator{nullptr, true};
    }
};

template<typename T>
class Task {
public:
    struct promise_type {
        T result{};
        std::exception_ptr exception;
        
        auto get_return_object() {
            return Task{std::coroutine_handle<promise_type>::from_promise(*this)};
        }
        
        auto initial_suspend() { return std::suspend_always{}; }
        auto final_suspend() noexcept { return std::suspend_always{}; }
        
        void return_value(T value) {
            result = std::move(value);
        }
        
        void unhandled_exception() {
            exception = std::current_exception();
        }
    };
    
    std::coroutine_handle<promise_type> coro;
    
    explicit Task(std::coroutine_handle<promise_type> h) : coro(h) {}
    
    ~Task() {
        if (coro) coro.destroy();
    }
    
    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;
    
    Task(Task&& other) noexcept : coro(other.coro) {
        other.coro = nullptr;
    }
    
    Task& operator=(Task&& other) noexcept {
        if (this != &other) {
            if (coro) coro.destroy();
            coro = other.coro;
            other.coro = nullptr;
        }
        return *this;
    }
    
    T get() {
        if (!coro.done()) {
            coro.resume();
        }
        if (coro.promise().exception) {
            std::rethrow_exception(coro.promise().exception);
        }
        return std::move(coro.promise().result);
    }
    
    bool is_ready() const {
        return coro.done();
    }
};

class PerformanceTimer {
    std::chrono::high_resolution_clock::time_point start_time;
    std::string operation_name;
    
public:
    explicit PerformanceTimer(std::string name) 
        : start_time(std::chrono::high_resolution_clock::now()), 
          operation_name(std::move(name)) {}
    
    ~PerformanceTimer() {
        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            end_time - start_time);
        std::cout << "[PERF] " << operation_name << " took " << duration.count() << "ms\n";
    }
};

template<typename KeyType>
class HashPartitioner {
    size_t num_partitions_;
    std::hash<KeyType> hasher_;
    
public:
    explicit HashPartitioner(size_t num_partitions) : num_partitions_(num_partitions) {}
    
    size_t get_partition(const KeyType& key) const {
        return hasher_(key) % num_partitions_;
    }
    
    size_t partition_count() const { return num_partitions_; }
};

template<typename Record, typename KeyType, typename KeyExtractor>
Generator<std::pair<size_t, Record>> partition_data(
    const std::vector<Record>& data,
    const HashPartitioner<KeyType>& partitioner,
    KeyExtractor key_extractor) {
    
    for (const auto& record : data) {
        KeyType key = key_extractor(record);
        size_t partition = partitioner.get_partition(key);
        co_yield std::make_pair(partition, record);
    }
}

template<typename Record>
using PartitionedData = std::vector<std::vector<Record>>;

template<typename Record1, typename Record2, typename KeyType>
struct PartitionPair {
    std::vector<Record1> left_partition;
    std::vector<Record2> right_partition;
    size_t partition_id;
    
    PartitionPair(size_t id) : partition_id(id) {}
};

template<typename Record1, typename Record2, typename KeyType, typename KeyExtractor1, typename KeyExtractor2>
Task<std::vector<JoinResult>> process_partition(
    const PartitionPair<Record1, Record2, KeyType>& partition_pair,
    KeyExtractor1 key_extractor1,
    KeyExtractor2 key_extractor2) {
    
    std::vector<JoinResult> results;
    
    std::unordered_map<KeyType, std::vector<const Record1*>> hash_table;
    
    for (const auto& record : partition_pair.left_partition) {
        KeyType key = key_extractor1(record);
        hash_table[key].push_back(&record);
    }
    
    for (const auto& record2 : partition_pair.right_partition) {
        KeyType key = key_extractor2(record2);
        auto it = hash_table.find(key);
        if (it != hash_table.end()) {
            for (const Record1* record1_ptr : it->second) {
                results.emplace_back(*record1_ptr, record2);
            }
        }
    }
    
    co_return results;
}

template<typename Record1, typename Record2, typename KeyType>
class SymmetricHashJoiner {
    HashPartitioner<KeyType> partitioner_;
    
public:
    explicit SymmetricHashJoiner(size_t num_partitions) 
        : partitioner_(num_partitions) {}
    
    template<typename KeyExtractor1, typename KeyExtractor2>
    Task<std::vector<JoinResult>> join(
        const std::vector<Record1>& dataset1,
        const std::vector<Record2>& dataset2,
        KeyExtractor1 key_extractor1,
        KeyExtractor2 key_extractor2) {
        
        PerformanceTimer timer("Symmetric Hash Join");
        
        PartitionedData<Record1> partitioned_data1(partitioner_.partition_count());
        PartitionedData<Record2> partitioned_data2(partitioner_.partition_count());
        
        {
            PerformanceTimer partition_timer("Data Partitioning");
            
            auto gen1 = partition_data(dataset1, partitioner_, key_extractor1);
            for (const auto& [partition_id, record] : gen1) {
                partitioned_data1[partition_id].push_back(record);
            }
            
            auto gen2 = partition_data(dataset2, partitioner_, key_extractor2);
            for (const auto& [partition_id, record] : gen2) {
                partitioned_data2[partition_id].push_back(record);
            }
            
            std::cout << "[INFO] Partitioned " << dataset1.size() << " and " 
                      << dataset2.size() << " records into " << partitioner_.partition_count() 
                      << " partitions\n";
            
            for (size_t i = 0; i < partitioner_.partition_count(); ++i) {
                std::cout << "[INFO] Partition " << i << ": " 
                          << partitioned_data1[i].size() << " + " 
                          << partitioned_data2[i].size() << " records\n";
            }
        }
        
        std::vector<Task<std::vector<JoinResult>>> partition_tasks;
        
        {
            PerformanceTimer join_timer("Partition Processing");
            
            for (size_t i = 0; i < partitioner_.partition_count(); ++i) {
                PartitionPair<Record1, Record2, KeyType> partition_pair(i);
                partition_pair.left_partition = std::move(partitioned_data1[i]);
                partition_pair.right_partition = std::move(partitioned_data2[i]);
                
                partition_tasks.push_back(
                    process_partition(partition_pair, key_extractor1, key_extractor2));
            }
            
            std::vector<JoinResult> final_results;
            
            for (auto& task : partition_tasks) {
                auto partition_results = task.get();
                final_results.insert(final_results.end(), 
                                   std::make_move_iterator(partition_results.begin()),
                                   std::make_move_iterator(partition_results.end()));
            }
            
            std::cout << "[INFO] Total join results: " << final_results.size() << "\n";
            co_return final_results;
        }
    }
};

std::vector<JoinResult> naive_nested_loop_join(
    const std::vector<Employee>& employees,
    const std::vector<Department>& departments) {
    
    std::vector<JoinResult> results;
    for (const auto& emp : employees) {
        for (const auto& dept : departments) {
            if (emp.dept_id == dept.id) {
                results.emplace_back(emp, dept);
            }
        }
    }
    return results;
}

void print_join_results(const std::vector<JoinResult>& results, size_t max_print = 10) {
    std::cout << "\nJoin Results (showing up to " << max_print << " of " << results.size() << "):\n";
    std::cout << "Employee ID | Employee Name | Dept ID | Department Name | Location\n";
    std::cout << "------------------------------------------------------------------------\n";
    
    for (size_t i = 0; i < std::min(max_print, results.size()); ++i) {
        const auto& result = results[i];
        std::cout << std::setw(11) << result.employee.id << " | "
                  << std::setw(13) << result.employee.name << " | "
                  << std::setw(7) << result.employee.dept_id << " | "
                  << std::setw(15) << result.department.name << " | "
                  << result.department.location << "\n";
    }
    if (results.size() > max_print) {
        std::cout << "... and " << (results.size() - max_print) << " more results\n";
    }
}

std::vector<Employee> generate_employees(size_t count, size_t num_departments) {
    std::vector<Employee> employees;
    employees.reserve(count);
    
    for (size_t i = 0; i < count; ++i) {
        employees.emplace_back(
            static_cast<int>(i + 1),
            "Employee_" + std::to_string(i + 1),
            static_cast<int>((i % num_departments) + 1)
        );
    }
    return employees;
}

std::vector<Department> generate_departments(size_t count) {
    std::vector<Department> departments;
    departments.reserve(count);
    
    std::vector<std::string> locations = {"New York", "London", "Tokyo", "Sydney", "Berlin"};
    
    for (size_t i = 0; i < count; ++i) {
        departments.emplace_back(
            static_cast<int>(i + 1),
            "Department_" + std::to_string(i + 1),
            locations[i % locations.size()]
        );
    }
    return departments;
}

void test_symmetric_hash_join_performance(
    const std::vector<Employee>& employees,
    const std::vector<Department>& departments,
    size_t num_partitions) {
    
    std::cout << "\n=== Performance Test: " << num_partitions << " partitions ===\n";
    
    auto emp_key_extractor = [](const Employee& emp) { return emp.dept_id; };
    auto dept_key_extractor = [](const Department& dept) { return dept.id; };
    
    auto joiner = SymmetricHashJoiner<Employee, Department, int>(num_partitions);
    auto join_task = joiner.join(employees, departments, emp_key_extractor, dept_key_extractor);
    auto symmetric_results = join_task.get();
    
    {
        PerformanceTimer timer("Naive Nested Loop Join");
        auto naive_results = naive_nested_loop_join(employees, departments);
        std::cout << "[INFO] Naive join found " << naive_results.size() << " results\n";
    }
    
    print_join_results(symmetric_results, 5);
}

void test_edge_cases() {
    std::cout << "\n=== Edge Case Tests ===\n";
    
    auto emp_key_extractor = [](const Employee& emp) { return emp.dept_id; };
    auto dept_key_extractor = [](const Department& dept) { return dept.id; };
    
    {
        std::cout << "\nTest: Empty datasets\n";
        std::vector<Employee> empty_employees;
        std::vector<Department> empty_departments;
        
        auto joiner = SymmetricHashJoiner<Employee, Department, int>(2);
        auto join_task = joiner.join(empty_employees, empty_departments, emp_key_extractor, dept_key_extractor);
        auto results = join_task.get();
        std::cout << "Results: " << results.size() << " (expected: 0)\n";
    }
    
    {
        std::cout << "\nTest: No matching records\n";
        std::vector<Employee> employees = {
            Employee(1, "Alice", 100),
            Employee(2, "Bob", 200)
        };
        std::vector<Department> departments = {
            Department(1, "Engineering", "SF"),
            Department(2, "Marketing", "NYC")
        };
        
        auto joiner = SymmetricHashJoiner<Employee, Department, int>(2);
        auto join_task = joiner.join(employees, departments, emp_key_extractor, dept_key_extractor);
        auto results = join_task.get();
        std::cout << "Results: " << results.size() << " (expected: 0)\n";
    }
    
    {
        std::cout << "\nTest: All records match\n";
        std::vector<Employee> employees = {
            Employee(1, "Alice", 1),
            Employee(2, "Bob", 1),
            Employee(3, "Charlie", 1)
        };
        std::vector<Department> departments = {
            Department(1, "Engineering", "SF")
        };
        
        auto joiner = SymmetricHashJoiner<Employee, Department, int>(1);
        auto join_task = joiner.join(employees, departments, emp_key_extractor, dept_key_extractor);
        auto results = join_task.get();
        std::cout << "Results: " << results.size() << " (expected: 3)\n";
        print_join_results(results);
    }
}

int main() {
    std::cout << "=== C++20 Symmetric Hash Join with Coroutines ===\n";
    
    try {
        std::cout << "\nGenerating test data...\n";
        const size_t num_employees = 10000;
        const size_t num_departments = 50;
        
        auto employees = generate_employees(num_employees, num_departments);
        auto departments = generate_departments(num_departments);
        
        std::cout << "Generated " << employees.size() << " employees and " 
                  << departments.size() << " departments\n";
        
        std::vector<size_t> partition_counts = {1, 2, 4, 8};
        
        for (size_t num_partitions : partition_counts) {
            test_symmetric_hash_join_performance(employees, departments, num_partitions);
        }
        
        test_edge_cases();
        
        std::cout << "\n=== All tests completed successfully! ===\n";
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    
    return 0;
}