# C++20 Symmetric Hash Join with Coroutines

A complete implementation of the symmetric hash join algorithm using modern C++20 coroutines. This implementation demonstrates distributed-style joining of two datasets using hash partitioning, showcasing the power of coroutines for data processing pipelines.

## Features

- **Modern C++20 Coroutines**: Uses `co_await`, `co_yield`, and `co_return` for elegant asynchronous data processing
- **Generic Design**: Supports any join key types with customizable key extractors
- **Hash Partitioning**: Distributes data across multiple partitions for efficient processing
- **Performance Monitoring**: Built-in timing and metrics collection
- **Memory Efficient**: RAII-compliant with proper exception handling
- **Comprehensive Testing**: Includes edge cases and performance comparisons

## Technical Architecture

### Core Components

1. **HashPartitioner**: Generic hash-based data partitioner
2. **Generator<T>**: Coroutine-based data streaming
3. **Task<T>**: Coroutine task for asynchronous processing
4. **SymmetricHashJoiner**: Main coordinator class

### Algorithm Flow

1. **Partitioning Phase**: Both datasets are hashed using the same hash function on join keys and distributed to appropriate partitions using generator coroutines
2. **Local Join Phase**: Each partition is processed by a coroutine task that builds a hash table from one relation and probes with the other
3. **Coordination**: Multiple partition processors run concurrently, with results collected and merged

## Build Instructions

### Requirements

- C++20 compatible compiler (GCC 10+, Clang 10+, MSVC 19.29+)
- Standard library with coroutine support

### Compilation

#### Prerequisites
Ensure you have a complete C++20 toolchain installed:

- **Linux**: Install `gcc-10` or later with `libstdc++` or `clang-10` with `libc++`
- **macOS**: Install Xcode Command Line Tools: `xcode-select --install`
- **Windows**: Install Visual Studio 2019 16.11 or later

#### Linux/macOS with GCC:
```bash
g++ -std=c++20 -fcoroutines -O2 symmetric_hash_join.cpp -o symmetric_hash_join
```

#### Linux/macOS with Clang:
```bash
clang++ -std=c++20 -stdlib=libc++ -O2 symmetric_hash_join.cpp -o symmetric_hash_join
```

#### Windows with MSVC:
```cmd
cl /std:c++20 /O2 symmetric_hash_join.cpp
```

#### Alternative: Compatible Version (No Coroutines)
If you encounter coroutine support issues, use the compatible version:
```bash
g++ -std=c++17 -O2 symmetric_hash_join_compatible.cpp -o symmetric_hash_join_compatible
```

#### Using the Makefile
```bash
make          # Build the project
make test     # Build and run tests
make clean    # Clean build artifacts
```

#### Troubleshooting
- If compilation fails with "coroutine not found", your compiler may not support C++20 coroutines
- Use the `symmetric_hash_join_compatible.cpp` version which demonstrates the same algorithm without coroutines
- On macOS, ensure Xcode Command Line Tools are properly installed: `xcode-select --install`

### Running the Demo

```bash
./symmetric_hash_join
```

## Usage Example

```cpp
#include "symmetric_hash_join.cpp"

// Define your data structures
struct Employee { int id; std::string name; int dept_id; };
struct Department { int id; std::string name; std::string location; };

// Create key extractors
auto emp_key_extractor = [](const Employee& emp) { return emp.dept_id; };
auto dept_key_extractor = [](const Department& dept) { return dept.id; };

// Set up the joiner with desired number of partitions
auto joiner = SymmetricHashJoiner<Employee, Department, int>(4);

// Perform the join (this is a coroutine!)
auto join_task = joiner.join(employees, departments, emp_key_extractor, dept_key_extractor);
auto results = join_task.get();
```

## Performance Characteristics

The implementation demonstrates several performance aspects:

- **Partition Distribution**: Shows how data is distributed across partitions
- **Time Measurements**: Separate timing for partitioning and join phases
- **Comparison**: Benchmarked against naive nested loop join
- **Scalability**: Tests with different partition counts (1, 2, 4, 8)

### Sample Output

```
=== Performance Test: 4 partitions ===
[INFO] Partitioned 10000 and 50 records into 4 partitions
[INFO] Partition 0: 2503 + 13 records
[INFO] Partition 1: 2463 + 12 records
[INFO] Partition 2: 2520 + 13 records
[INFO] Partition 3: 2514 + 12 records
[INFO] Total join results: 10000
[PERF] Partition Processing took 2ms
[PERF] Symmetric Hash Join took 5ms
[PERF] Naive Nested Loop Join took 125ms
```

## Coroutine Usage

The implementation showcases three main coroutine patterns:

### 1. Generator Coroutines (`co_yield`)
```cpp
Generator<std::pair<size_t, Record>> partition_data(...) {
    for (const auto& record : data) {
        KeyType key = key_extractor(record);
        size_t partition = partitioner.get_partition(key);
        co_yield std::make_pair(partition, record);  // Lazy data streaming
    }
}
```

### 2. Task Coroutines (`co_return`)
```cpp
Task<std::vector<JoinResult>> process_partition(...) {
    std::vector<JoinResult> results;
    // ... perform local join ...
    co_return results;  // Asynchronous processing
}
```

### 3. Coordinator Pattern (`co_await`)
```cpp
Task<std::vector<JoinResult>> join(...) {
    // Set up partitions using generators
    auto gen1 = partition_data(dataset1, partitioner_, key_extractor1);
    
    // Launch partition processors as tasks
    std::vector<Task<std::vector<JoinResult>>> partition_tasks;
    // ...
    
    // Collect results from all tasks
    for (auto& task : partition_tasks) {
        auto partition_results = task.get();  // Could be co_await in full async
        // ...
    }
    
    co_return final_results;
}
```

## Testing

The implementation includes comprehensive tests:

- **Performance Tests**: Multiple partition configurations
- **Edge Cases**: Empty datasets, no matches, all matches
- **Correctness**: Comparison with naive implementation
- **Load Balancing**: Partition distribution metrics

## Memory Management

- **RAII Compliant**: All resources properly managed
- **Move Semantics**: Efficient data movement throughout pipeline
- **Exception Safety**: Proper cleanup in coroutine destructors
- **Zero-Copy**: Uses references and pointers where possible

## Extensions

The design supports easy extensions:

- **Custom Hash Functions**: Replace `std::hash` with custom hashers
- **Different Join Types**: Extend beyond inner joins
- **Async I/O**: Replace in-memory data with file/network sources
- **Load Balancing**: Implement dynamic partition sizing

## Limitations

- Currently supports inner joins only
- In-memory processing (no spill-to-disk)
- Single-threaded execution (easily extensible to multi-threaded)
- Fixed partition count (set at construction time)

## License

This is a demonstration implementation for educational purposes.