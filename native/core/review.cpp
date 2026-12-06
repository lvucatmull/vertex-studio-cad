#include "document.hpp"
namespace studio {
std::vector<Matrix> Document::review_pose(int at) const {
 if(at<1||at>end)throw std::runtime_error("Review frame outside shot");
 Document snapshot;snapshot.joints=joints;snapshot.layers=layers;snapshot.layer_channels=layer_channels;snapshot.ik=ik;snapshot.constraints=constraints;snapshot.end=end;snapshot.fps=fps;snapshot.frame=at;snapshot.evaluate_scene();return snapshot.world;
}
}
