#include <iostream>
#include <map>
#include <set>
#include <vector>

class ConsistentHashRing {
private:
  std::vector<std::string> workers_ip;
  std::map<int, std::string> ring;
  std::set<int> sorted_keys;

public:
  void add_worker(std::string worker_ip);
  std::string get_responsible_worker(std::string key);
  bool is_worker_responsible(std::string key, std::string worker_ip);
  ConsistentHashRing(std::vector<std::string> workers_ip)
      : workers_ip(workers_ip){};
};
