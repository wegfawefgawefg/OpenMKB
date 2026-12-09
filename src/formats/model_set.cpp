// Picking models out of a set.
#include "formats/model.hpp"

#include <algorithm>

// the pictures a model uses, in the order its layers first name them (its texObjs)
std::vector<int> pictures_of(const Model& model) {
    std::vector<int> found;
    for (const ModelShape& shape : model.shapes) {
        for (int i = 0; i < shape.layer_count; ++i) {
            const int texture = shape.layers[i].texture;
            if (texture >= 0 && std::find(found.begin(), found.end(), texture) == found.end()) {
                found.push_back(texture);
            }
        }
    }
    return found;
}

// these models of a set (or copies made of them), with only the pictures they use
ModelSet just_models(const ModelSet& set, std::span<const Model> models) {
    ModelSet out;
    std::vector<int> moved(set.textures.size(), -1);
    for (Model model : models) {
        for (ModelShape& shape : model.shapes) {
            for (int i = 0; i < shape.layer_count; ++i) {
                int& texture = shape.layers[i].texture;
                if (texture < 0 || texture >= static_cast<int>(set.textures.size())) {
                    continue;
                }
                if (moved[texture] < 0) {
                    moved[texture] = static_cast<int>(out.textures.size());
                    out.textures.push_back(set.textures[texture]);
                }
                texture = moved[texture];
            }
        }
        out.models.push_back(std::move(model));
    }
    return out;
}
