#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "src/core/io/GeoJsonValue.hpp"
#include "src/geometry/physics/SdfGeometryLibrary.hpp"
#include "src/geometry/physics/SdfRigidBody.hpp"
#include "src/world/characters/CharacterInteractionObject.hpp"
#include "src/world/characters/CharacterInteractionObjectState.hpp"

class CharacterGroundSurface;

// Immutable world-space interaction environment: analytic SDF object
// definitions (rendered by the scene octree or dynamic-SDF bodies) plus a
// shared SdfGeometryLibrary and broad-phase/narrow-phase queries built on the
// existing SdfCollisionDetector/SdfRigidBody infrastructure.
class CharacterInteractionEnvironment {
public:
    CharacterInteractionEnvironment() = default;

    void clear();
    // Returns a copy of the environment with all object definitions (and
    // therefore initial dynamic object placements) translated by `delta`.
    CharacterInteractionEnvironment translated(const glm::vec3& delta) const;
    void translateAll(const glm::vec3& delta);
    bool empty() const { return objects_.empty(); }
    uint32_t objectCount() const { return static_cast<uint32_t>(objects_.size()); }
    const std::vector<CharacterInteractionObject>& objects() const {
        return objects_;
    }
    const CharacterInteractionObject* object(uint32_t id) const;
    const CharacterInteractionObject* objectByName(const std::string& name) const;
    int objectIndex(uint32_t id) const;
    int objectIndexByName(const std::string& name) const;
    const SdfGeometryLibrary& geometryLibrary() const { return library_; }
    const SdfLocalGeometry& geometry(uint32_t geometryId) const {
        return library_.get(geometryId);
    }

    // Adds an object with an explicit analytic geometry. Assigns geometry and
    // object ids when zero; rejects duplicate non-zero ids.
    bool addObject(CharacterInteractionObject object,
                   const SdfLocalGeometry& geometry,
                   uint32_t* outId = nullptr,
                   std::string* error = nullptr);
    bool addBox(const std::string& name,
                CharacterInteractionObjectRole role,
                const glm::vec3& center, const glm::vec3& halfExtents,
                const glm::quat& orientation = glm::quat(1, 0, 0, 0),
                bool movable = true, float massKg = 1.0f,
                uint32_t* outId = nullptr);
    bool addSphere(const std::string& name,
                   CharacterInteractionObjectRole role,
                   const glm::vec3& center, float radius,
                   bool movable = true, float massKg = 1.0f,
                   uint32_t* outId = nullptr);
    bool addCylinder(const std::string& name,
                     CharacterInteractionObjectRole role,
                     const glm::vec3& center, float radius, float halfHeight,
                     const glm::quat& orientation = glm::quat(1, 0, 0, 0),
                     bool movable = true, float massKg = 1.0f,
                     uint32_t* outId = nullptr);
    bool addCapsule(const std::string& name,
                    CharacterInteractionObjectRole role,
                    const glm::vec3& center, float radius, float halfHeight,
                    const glm::quat& orientation = glm::quat(1, 0, 0, 0),
                    bool movable = true, float massKg = 1.0f,
                    uint32_t* outId = nullptr);

    // Scene JSON loading (top-level document objects are static environment
    // geometry; sceneConfiguration.interaction.objects are dynamic props).
    bool loadSceneObjects(const std::vector<geojson::Value>& objects,
                          std::string* error = nullptr);
    bool loadInteractionConfiguration(const geojson::Value* sceneConfiguration,
                                      std::string* error = nullptr);
    bool loadSceneFile(const std::string& path,
                       std::string* error = nullptr);

    // World-space SDF queries using the shared SdfGeometryLibrary and
    // SdfCollisionDetector. `state` supplies the runtime transform (static
    // objects ignore it and use their definition transform).
    SdfRigidBody proxyBody(const CharacterInteractionObject& object,
                           const CharacterInteractionObjectState& state) const;
    SdfRigidBody staticBody(
        const CharacterInteractionObject& object) const;
    void worldBounds(const CharacterInteractionObject& object,
                     const CharacterInteractionObjectState& state,
                     glm::vec3& outMin, glm::vec3& outMax) const;
    float evaluateSignedDistance(
        const CharacterInteractionObject& object,
        const CharacterInteractionObjectState& state,
        const glm::vec3& worldPoint,
        glm::vec3* outNormal = nullptr) const;
    void closestSurfacePoint(
        const CharacterInteractionObject& object,
        const CharacterInteractionObjectState& state,
        const glm::vec3& worldPoint, glm::vec3& outPoint,
        glm::vec3& outNormal, float& outDistance) const;

    // Nearest ray hit against all objects whose mask accepts `queryMask`,
    // excluding `excludeId`. Uses SdfCollisionDetector::rayCastBody with
    // rayAabb broad-phase rejection.
    bool raycast(std::span<const CharacterInteractionObjectState> states,
                 const glm::vec3& origin, const glm::vec3& direction,
                 float maxDistance, uint32_t excludeId, uint32_t queryMask,
                 uint32_t& outObjectId, glm::vec3& outPoint,
                 glm::vec3& outNormal) const;

    // Highest support surface below (x,z) considering ground + environment
    // objects (excluding excludeId and objects not colliding with environment).
    bool supportHeightAt(const CharacterGroundSurface& ground,
                         std::span<const CharacterInteractionObjectState> states,
                         float x, float z, float startY, uint32_t excludeId,
                         float& outHeight, uint32_t& outObjectId,
                         glm::vec3& outNormal) const;

private:
    bool parseObjectJson(const geojson::Value& value,
                         bool dynamicDefault, bool allowSkipGround,
                         uint32_t* outId, std::string* error);
    static void applyAffordanceJson(CharacterInteractionAffordance& affordance,
                                    const geojson::Value& node);

    SdfGeometryLibrary library_;
    std::vector<CharacterInteractionObject> objects_;
    uint32_t nextObjectId_ = 1u;
};
