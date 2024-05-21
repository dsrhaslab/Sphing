#include "consistent_hash_ring.h"
#include "murmurhash3/MurmurHash3.h"

#define HASH_SEED 2024

size_t hash(const std::string &str) {
  uint32_t hash_value;
  MurmurHash3_x86_128(str.c_str(), str.size(), HASH_SEED, &hash_value);
  return hash_value;
}

// Function to add Node in the ring
void ConsistentHashRing::add_worker(std::string worker_ip) {
  std::cout << "Adding worker: " << worker_ip << std::endl;
  for (int i = 0; i < workers_ip.size(); ++i) {
    int replica_key = hash(worker_ip);
    ring[replica_key] = worker_ip;
    sorted_keys.insert(replica_key);
  }
  std::cout << "Worker added: " << worker_ip << std::endl;
}

std::string ConsistentHashRing::get_responsible_worker(std::string key) {
  if (ring.empty()) {
    std::cerr << "Hash Ring is empty" << std::endl;
    exit(1);
  }
  int hash_value = hash(key);
  auto it = sorted_keys.lower_bound(hash_value);

  if (it == sorted_keys.end()) {
    // Wrap around to the beginning of the ring
    it = sorted_keys.begin();
  }
  std::cout << "RESPONSIBLE WORKER FOR " << key << ": " << ring[*it]
            << std::endl;
  return ring[*it];
}

bool ConsistentHashRing::is_worker_responsible(std::string key,
                                               std::string worker_ip) {
  return get_responsible_worker(key) == worker_ip;
}

ConsistentHashRing::ConsistentHashRing(std::vector<std::string> workers_ip_) {
  workers_ip = workers_ip_;
  std::cout << "Number of workers: " << workers_ip.size() << std::endl;
  for (auto worker_ip : workers_ip) {
    add_worker(worker_ip);
  }
}