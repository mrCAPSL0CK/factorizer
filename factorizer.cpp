#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace std;
using ull = uint64_t;
using u128 = unsigned __int128;

constexpr ull MAX_SEARCH_LIMIT = 1'000'000'000'000ULL; // 1 trillion
constexpr ull SEGMENT_ODDS = 1'000'000ULL;
constexpr int REPORT_SECONDS = 15;

const unsigned THREADS = max(1u, thread::hardware_concurrency());

atomic<ull> next_segment{0};
atomic<ull> completed_segments{0};
atomic<ull> primes_scanned{0};
atomic<ull> filtered{0};
atomic<ull> exact_tests{0};
atomic<ull> factors_found{0};

mutex data_mutex;
vector<ull> factors;
vector<uint8_t> completed;
string checkpoint_file;

ull mod_pow(ull base, ull exp, ull mod) {
    ull result = 1 % mod;
    base %= mod;
    while (exp) {
        if (exp & 1) result = (u128)result * base % mod;
        base = (u128)base * base % mod;
        exp >>= 1;
    }
    return result;
}

// Deterministic Miller-Rabin for all 64-bit unsigned integers.
bool is_prime64(ull n) {
    if (n < 2) return false;
    for (ull p : {2ULL, 3ULL, 5ULL, 7ULL, 11ULL, 13ULL,
                  17ULL, 19ULL, 23ULL, 29ULL, 31ULL, 37ULL}) {
        if (n % p == 0) return n == p;
    }

    ull d = n - 1;
    int s = 0;
    while ((d & 1) == 0) {
        d >>= 1;
        ++s;
    }

    for (ull a : {2ULL, 325ULL, 9375ULL, 28178ULL,
                  450775ULL, 9780504ULL, 1795265022ULL}) {
        if (a % n == 0) continue;
        ull x = mod_pow(a, d, n);
        if (x == 1 || x == n - 1) continue;

        bool witness = true;
        for (int r = 1; r < s; ++r) {
            x = (u128)x * x % n;
            if (x == n - 1) {
                witness = false;
                break;
            }
        }
        if (witness) return false;
    }
    return true;
}

// Tests whether p divides 10^(100^100) - 3.
// Fermat reduction is valid here because p is prime.
bool exact_test(ull p) {
    ull exponent = mod_pow(100, 100, p - 1);
    ull value = mod_pow(10, exponent, p);
    return value == 3 % p;
}

vector<ull> generate_base_primes(ull limit) {
    ull root = (ull)sqrt((long double)limit);
    while ((root + 1) <= limit / (root + 1)) ++root;
    while (root > limit / root) --root;

    vector<uint8_t> sieve((size_t)root + 1, 1);
    sieve[0] = 0;
    if (root >= 1) sieve[1] = 0;

    for (ull p = 2; p <= root / p; ++p) {
        if (sieve[(size_t)p]) {
            for (ull j = p * p; j <= root; j += p)
                sieve[(size_t)j] = 0;
        }
    }

    vector<ull> primes;
    for (ull p = 2; p <= root; ++p)
        if (sieve[(size_t)p]) primes.push_back(p);
    return primes;
}

void save_checkpoint() {
    vector<uint8_t> snapshot;
    vector<ull> saved_factors;
    {
        lock_guard<mutex> lock(data_mutex);
        snapshot = completed;
        saved_factors = factors;
    }

    const string temp = checkpoint_file + ".tmp";
    {
        ofstream out(temp);
        if (!out) {
            cerr << "WARNING: Could not write checkpoint.\n";
            return;
        }
        out << "FACTOR_CHECKPOINT_V2\n";
        for (ull i = 0; i < snapshot.size(); ++i)
            if (snapshot[(size_t)i]) out << "DONE " << i << '\n';
        for (ull p : saved_factors) out << "FACTOR " << p << '\n';
    }

    error_code ec;
    filesystem::remove(checkpoint_file, ec);
    ec.clear();
    filesystem::rename(temp, checkpoint_file, ec);
    if (ec) cerr << "WARNING: Checkpoint replacement failed: " << ec.message() << '\n';
}

void load_checkpoint(ull limit) {
    ifstream in(checkpoint_file);
    if (!in) {
        cout << "No checkpoint for this search limit. Starting fresh.\n";
        return;
    }

    string type;
    ull value;
    ull restored = 0;
    string first_line;
    getline(in, first_line);
    if (first_line != "FACTOR_CHECKPOINT_V2") {
        cout << "Old or unrecognized checkpoint format. Starting fresh.\n";
        return;
    }

    while (in >> type >> value) {
        if (type == "DONE" && value < completed.size()) {
            if (!completed[(size_t)value]) {
                completed[(size_t)value] = 1;
                ++restored;
            }
        } else if (type == "FACTOR" && value <= limit) {
            if (find(factors.begin(), factors.end(), value) == factors.end())
                factors.push_back(value);
        }
    }

    completed_segments = restored;
    factors_found = factors.size();
    cout << "Restored completed segments: " << restored << '\n';
    cout << "Restored factors: " << factors.size() << '\n';
}

void process_segment(ull low, ull high, const vector<ull>& base_primes) {
    const ull count = (high - low) / 2 + 1;
    vector<uint8_t> sieve((size_t)count, 0);

    for (ull p : base_primes) {
        if (p == 2) continue;
        if (p > high / p) break;

        ull start = p * p;
        if (start < low) {
            ull rem = low % p;
            start = rem == 0 ? low : low + (p - rem);
        }
        if ((start & 1) == 0) start += p;
        if (start > high) continue;

        for (ull j = start; j <= high; ) {
            sieve[(size_t)((j - low) / 2)] = 1;
            if (high - j < 2 * p) break;
            j += 2 * p;
        }
    }

    for (ull i = 0; i < count; ++i) {
        if (sieve[(size_t)i]) continue;
        ull p = low + 2 * i;
        ++primes_scanned;

        // For this target, primes dividing it must be 1 or 11 modulo 12.
        const ull residue = p % 12;
        if (residue != 1 && residue != 11) {
            ++filtered;
            continue;
        }

        ++exact_tests;
        if (exact_test(p)) {
            if (!is_prime64(p)) {
                cout << "\nComposite candidate rejected: " << p << '\n';
                continue;
            }

            lock_guard<mutex> lock(data_mutex);
            if (find(factors.begin(), factors.end(), p) == factors.end()) {
                factors.push_back(p);
                ++factors_found;
                cout << "\n*** PRIME FACTOR FOUND: " << p << " ***\n";
            }
        }
    }
}

void worker(const vector<ull>& base_primes, ull total_segments, ull max_odd) {
    while (true) {
        ull segment = next_segment.fetch_add(1);
        if (segment >= total_segments) break;

        {
            lock_guard<mutex> lock(data_mutex);
            if (completed[(size_t)segment]) continue;
        }

        ull low = 7 + 2 * segment * SEGMENT_ODDS;
        ull high = min(max_odd, low + 2 * (SEGMENT_ODDS - 1));
        process_segment(low, high, base_primes);

        {
            lock_guard<mutex> lock(data_mutex);
            completed[(size_t)segment] = 1;
            ++completed_segments;
        }
    }
}

int main() {
    cout << "========================================\n";
    cout << " PRIME FACTORIZER - CONFIGURABLE VERSION\n";
    cout << "========================================\n";
    cout << "Target: N = 10^(100^100) - 3\n";
    cout << "Supported search limit: 7 to " << MAX_SEARCH_LIMIT << '\n';
    cout << "CPU threads: " << THREADS << "\n\n";

    cout << "Enter the maximum factor to search for (for example 1000000000): ";
    ull limit;
    if (!(cin >> limit)) {
        cerr << "Invalid input. Enter a whole number using digits only.\n";
        return 1;
    }
    if (limit < 7 || limit > MAX_SEARCH_LIMIT) {
        cerr << "Search limit must be between 7 and "
             << MAX_SEARCH_LIMIT << ".\n";
        return 1;
    }

    checkpoint_file = "factorizer_checkpoint_" + to_string(limit) + ".txt";

    cout << "\nSearch limit: " << limit << '\n';
    cout << "Checkpoint: " << checkpoint_file << '\n';
    cout << "Odd numbers per segment: " << SEGMENT_ODDS << '\n';
    cout << "Status interval: " << REPORT_SECONDS << " seconds\n\n";

    cout << "Generating base primes...\n";
    auto base_primes = generate_base_primes(limit);
    cout << "Base primes generated: " << base_primes.size() << '\n';

    ull max_odd = (limit & 1) ? limit : limit - 1;
    ull total_segments = (max_odd - 7) / (2 * SEGMENT_ODDS) + 1;
    completed.resize((size_t)total_segments, 0);

    cout << "Total segments: " << total_segments << '\n';
    load_checkpoint(limit);

    if (completed_segments >= total_segments) {
        cout << "\nAll segments for this limit are already completed.\n";
        cout << "Factors:\n";
        for (ull p : factors) cout << p << '\n';
        return 0;
    }

    cout << "\nSEARCH STARTED\n";
    auto start_time = chrono::steady_clock::now();
    auto last_report = start_time;
    vector<thread> workers;
    for (unsigned i = 0; i < THREADS; ++i)
        workers.emplace_back(worker, cref(base_primes), total_segments, max_odd);

    while (completed_segments < total_segments) {
        this_thread::sleep_for(chrono::seconds(1));
        auto now = chrono::steady_clock::now();
        double elapsed = chrono::duration<double>(now - start_time).count();
        double since_report = chrono::duration<double>(now - last_report).count();

        if (since_report >= REPORT_SECONDS) {
            ull done = completed_segments.load();
            double progress = 100.0 * done / total_segments;
            double speed = done / max(elapsed, 0.001);
            double remaining = (total_segments - done) / max(speed, 0.001);

            cout << fixed << setprecision(2);
            cout << "\n========== STATUS ==========\n";
            cout << "Progress: " << progress << "%\n";
            cout << "Segments: " << done << " / " << total_segments << '\n';
            cout << "Primes scanned: " << primes_scanned.load() << '\n';
            cout << "Filtered: " << filtered.load() << '\n';
            cout << "Exact tests: " << exact_tests.load() << '\n';
            cout << "Factors found: " << factors_found.load() << '\n';
            cout << "Segments/sec: " << speed << '\n';
            cout << "Elapsed: " << elapsed / 60.0 << " minutes\n";
            cout << "Estimated remaining: " << remaining / 60.0 << " minutes\n";
            cout << "Saving checkpoint...\n";
            save_checkpoint();
            cout << "Checkpoint saved.\n";
            cout << "============================\n";
            last_report = now;
        }
    }

    for (auto& t : workers) t.join();
    save_checkpoint();

    double total_time = chrono::duration<double>(
        chrono::steady_clock::now() - start_time).count();

    cout << "\n========================================\n";
    cout << " SEARCH COMPLETED\n";
    cout << "========================================\n";
    cout << "Search limit: " << limit << '\n';
    cout << "Primes scanned this run: " << primes_scanned.load() << '\n';
    cout << "Filtered this run: " << filtered.load() << '\n';
    cout << "Exact tests this run: " << exact_tests.load() << '\n';
    cout << "Factors found (including checkpoint): " << factors_found.load() << '\n';
    cout << "\nFACTORS:\n";
    for (ull p : factors) cout << p << '\n';
    cout << "\nRuntime this run: " << total_time << " seconds\n";
    cout << "Checkpoint saved: " << checkpoint_file << '\n';
    return 0;
}
