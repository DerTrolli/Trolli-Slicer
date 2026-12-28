#ifndef libslic3r_SeamPreparation_hpp_
#define libslic3r_SeamPreparation_hpp_

#include <cstddef>
#include <functional>
#include <memory>

namespace Slic3r {

class Print;

namespace SeamPlacerImpl {
struct ModelVisibility;
struct OcclusionSource;
}

// Trolli Slicer: calculates how well the points of the models are visible, on another thread while the models are sliced.
// It needs nothing but the models. SeamPlacer::init() calculates what is missing here, the result is the same.
class SeamPreparation {
public:
  SeamPreparation();
  ~SeamPreparation();

  // The objects that share their layers with another one have to be known.
  void start(const Print &print);
  void clear();

  void wait(const std::function<void(void)> &throw_if_canceled) const;
  // nullptr if it was not calculated. Only after wait().
  std::shared_ptr<const SeamPlacerImpl::ModelVisibility> find(const SeamPlacerImpl::OcclusionSource &source) const;

private:
  static constexpr size_t MAX_OBJECTS = 64;
  struct Data;
  std::unique_ptr<Data> m_data;
};

} // namespace Slic3r

#endif // libslic3r_SeamPreparation_hpp_
