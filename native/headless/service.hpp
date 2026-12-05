#pragma once
#include "../assets/asset_data.hpp"
#include "../core/raytrace.hpp"
#include <filesystem>
#include <functional>
namespace studio::headless {
namespace fs=std::filesystem;
// All filesystem and codec operations belong to the host adapter.
class Host {
public:
  fs::path root, assets, encoder;
  Host(fs::path,fs::path,fs::path);
  fs::path path(const std::string&,bool output=false) const;
  Json read(const std::string&) const;
  void save(const std::string&,const Json&) const;
  void encode(const std::string&,int,int,int,int,const std::function<RayImage(int)>&,bool) const;
};
class Service {
  Host host;
  Engine engine;
  AssetData asset;
  bool opened=false;
  std::string source;
  RayImage render(int,const Json&);
public:
  explicit Service(Host h):host(std::move(h)){}
  Json call(const std::string&,const Json&);
  static Json tools();
};
}
