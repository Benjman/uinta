#include "uinta/utils/fbx.h"

#include <absl/log/log.h>
#include <absl/strings/str_format.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <assimp/Importer.hpp>
#include <iterator>

#include "uinta/file.h"

namespace uinta {

std::vector<Mesh> processNode(aiNode* node, const aiScene* scene, const aiMatrix4x4& parentTransform) noexcept;
Mesh processMesh(aiMesh* mesh, const aiMatrix4x4& transform) noexcept;

StatusOr<std::vector<Mesh>> loadFbx(const std::string_view path) noexcept {
  auto resolvedPath = FindFile(path.data());
  if (!resolvedPath.has_value()) {
    return NotFoundError(absl::StrFormat("FBX file not found: %s", path));
  }

  Assimp::Importer importer;
  const auto* scene = importer.ReadFile(
      resolvedPath.value().c_str(), aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_SortByPType);
  if (scene == nullptr) {
    return InternalError(
        absl::StrFormat("Failed to parse %s: %s", resolvedPath.value().string(), importer.GetErrorString()));
  }
  auto result = processNode(scene->mRootNode, scene, aiMatrix4x4());
  LOG(INFO) << "Loaded .fbx: " << resolvedPath.value().string();
  return result;
}

Mesh processMesh(aiMesh* mesh, const aiMatrix4x4& transform) noexcept {
  const auto normalTransform = aiMatrix3x3(transform).Inverse().Transpose();
  size_t idxCount = 0;
  std::for_each(&mesh->mFaces[0], &mesh->mFaces[mesh->mNumFaces], [&idxCount](auto& v) { idxCount += v.mNumIndices; });
  std::vector<Vertex> vertices;
  std::vector<idx_t> indices;
  for (size_t i = 0; i < mesh->mNumVertices; i++) {
    auto v = transform * mesh->mVertices[i];
    auto n = (normalTransform * mesh->mNormals[i]).NormalizeSafe();
    auto uv = mesh->HasTextureCoords(0) ? mesh->mTextureCoords[0][i] : aiVector3D();
    vertices.push_back(Vertex{.position = {v.x, v.y, v.z}, .normal = {n.x, n.y, n.z}, .uv = {uv.x, uv.y}});
  }
  for (size_t i = 0; i < mesh->mNumFaces; i++) {
    auto face = mesh->mFaces[i];
    indices.reserve(face.mNumIndices);
    for (size_t ii = 0; ii < face.mNumIndices; ii++) {
      indices.push_back(face.mIndices[ii]);
    }
  }
  return {vertices, indices};
}

// Nodes are placed relative to their parent, so transforms accumulate on the way down the tree.
std::vector<Mesh> processNode(aiNode* node, const aiScene* scene, const aiMatrix4x4& parentTransform) noexcept {
  const auto transform = parentTransform * node->mTransformation;
  std::vector<Mesh> result;
  result.reserve(node->mNumMeshes);
  for (u32 i = 0; i < node->mNumMeshes; i++) {
    result.push_back(processMesh(scene->mMeshes[node->mMeshes[i]], transform));
  }

  for (u32 i = 0; i < node->mNumChildren; i++) {
    auto children = processNode(node->mChildren[i], scene, transform);
    result.insert(result.end(), std::make_move_iterator(children.begin()), std::make_move_iterator(children.end()));
  }

  return result;
}

}  // namespace uinta
