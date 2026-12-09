#pragma once
// Small helps for putting models in a scene.
#include "render/frame.hpp"

// the last draw in the scene from here on is this one
ModelDraw& add_model(Scene& scene, ModelId model, const Mtx& transform, Sort sort);
// square to the camera
Mtx facing(const Scene& scene, Vec3 pos);
Vec3 scene_eye(const Scene& scene);
float scene_depth(const Scene& scene, Vec3 pos); // in front of the camera
// of any placing and scaling
Mtx inverse(const Mtx& m);
Mtx mirror_about(Vec3 pos, Vec3 normal);
// 0 to 1, the same every run from the same seed
float roll(std::uint32_t& seed);
