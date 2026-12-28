#include "src/world/characters/CharacterInteractionEnvironment.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "src/core/io/DocumentJson.hpp"
#include "src/geometry/physics/SdfCollisionDetector.hpp"
#include "src/world/characters/CharacterGroundSurface.hpp"

namespace {

glm::quat quatFromEulerDeg(const glm::vec3& deg) {
    const glm::quat qx =
        glm::angleAxis(glm::radians(deg.x), glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::quat qy =
        glm::angleAxis(glm::radians(deg.y), glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::quat qz =
        glm::angleAxis(glm::radians(deg.z), glm::vec3(0.0f, 0.0f, 1.0f));
    return glm::normalize(qy * qx * qz);
}

bool readVec3(const geojson::Value& obj, const char* key, glm::vec3& out) {
    return documentJsonReadVec3(documentJsonMember(obj, key), out);
}

bool readNumber(const geojson::Value& obj, const char* key, double& out) {
    return documentJsonReadNumber(obj, key, out);
}

bool readBool(const geojson::Value& obj, const char* key, bool fallback) {
    bool value = fallback;
    if (documentJsonReadBool(obj, key, value)) return value;
    return fallback;
}

bool readString(const geojson::Value& obj, const char* key,
                std::string& out) {
    return documentJsonReadString(obj, key, out);
}

const geojson::Value* member(const geojson::Value& obj, const char* key) {
    return documentJsonMember(obj, key);
}

glm::quat rotationFromAxisYTo(const glm::vec3& axis) {
    const glm::vec3 a = glm::length(axis) > 1.0e-6f
                            ? glm::normalize(axis)
                            : glm::vec3(0.0f, 1.0f, 0.0f);
    const glm::vec3 up(0.0f, 1.0f, 0.0f);
    const float d = glm::dot(up, a);
    if (d > 0.99999f) return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    if (d < -0.99999f)
        return glm::angleAxis(glm::pi<float>(), glm::vec3(1.0f, 0.0f, 0.0f));
    return glm::normalize(glm::rotation(up, a));
}

constexpr float kInf = std::numeric_limits<float>::infinity();

CharacterInteractionObjectState findState(
    std::span<const CharacterInteractionObjectState> states,
    const CharacterInteractionObject& object) {
    for (const CharacterInteractionObjectState& s : states)
        if (s.id == object.id) {
            CharacterInteractionObjectState copy = s;
            if (!object.movable) {
                copy.position = object.position;
                copy.orientation = object.orientation;
            }
            return copy;
        }
    CharacterInteractionObjectState st;
    st.id = object.id;
    st.dynamic = object.movable;
    st.position = object.position;
    st.orientation = object.orientation;
    return st;
}

}  // namespace

CharacterInteractionEnvironment CharacterInteractionEnvironment::translated(
    const glm::vec3& delta) const {
    CharacterInteractionEnvironment copy = *this;
    copy.translateAll(delta);
    return copy;
}

void CharacterInteractionEnvironment::translateAll(const glm::vec3& delta) {
    if (!std::isfinite(delta.x) || !std::isfinite(delta.y) ||
        !std::isfinite(delta.z))
        return;
    for (CharacterInteractionObject& object : objects_)
        object.position += delta;
}

void CharacterInteractionEnvironment::clear() {
    library_.clear();
    objects_.clear();
    nextObjectId_ = 1u;
}

const CharacterInteractionObject* CharacterInteractionEnvironment::object(
    uint32_t id) const {
    const int idx = objectIndex(id);
    return idx >= 0 ? &objects_[static_cast<size_t>(idx)] : nullptr;
}

const CharacterInteractionObject*
CharacterInteractionEnvironment::objectByName(const std::string& name) const {
    const int idx = objectIndexByName(name);
    return idx >= 0 ? &objects_[static_cast<size_t>(idx)] : nullptr;
}

int CharacterInteractionEnvironment::objectIndex(uint32_t id) const {
    if (id == 0u) return -1;
    for (size_t i = 0; i < objects_.size(); ++i)
        if (objects_[i].id == id) return static_cast<int>(i);
    return -1;
}

int CharacterInteractionEnvironment::objectIndexByName(
    const std::string& name) const {
    for (size_t i = 0; i < objects_.size(); ++i)
        if (objects_[i].name == name) return static_cast<int>(i);
    return -1;
}

bool CharacterInteractionEnvironment::addObject(
    CharacterInteractionObject object, const SdfLocalGeometry& geometry,
    uint32_t* outId, std::string* error) {
    if (object.name.empty()) {
        if (error) *error = "interaction object requires a name";
        return false;
    }
    if (object.id != 0u && objectIndex(object.id) >= 0) {
        if (error) *error = "duplicate interaction object id";
        return false;
    }
    if (object.id == 0u) {
        while (objectIndex(nextObjectId_) >= 0) ++nextObjectId_;
        object.id = nextObjectId_++;
    } else if (object.id >= nextObjectId_) {
        nextObjectId_ = object.id + 1u;
    }
    SdfLocalGeometry safe = geometry;
    if (safe.type != SdfLocalShapeType::BrickWall &&
        safe.type != SdfLocalShapeType::BrickWallFragment)
        safe.recomputeLocalBounds();
    object.geometryId = library_.addGeometry(std::move(safe));
    object.sanitize();
    if (!object.valid()) {
        if (error) *error = "invalid interaction object";
        return false;
    }
    objects_.push_back(std::move(object));
    if (outId) *outId = objects_.back().id;
    return true;
}

bool CharacterInteractionEnvironment::addBox(
    const std::string& name, CharacterInteractionObjectRole role,
    const glm::vec3& center, const glm::vec3& halfExtents,
    const glm::quat& orientation, bool movable, float massKg,
    uint32_t* outId) {
    SdfLocalGeometry geometry;
    geometry.type = SdfLocalShapeType::Box;
    geometry.halfExtents = glm::max(glm::abs(halfExtents), glm::vec3(0.002f));
    CharacterInteractionObject object;
    object.name = name;
    object.role = role;
    object.position = center;
    object.orientation = glm::normalize(orientation);
    object.movable = movable;
    object.renderAsDynamicBody = movable;
    object.collisionGroup = movable ? CharacterInteractionObject::kGroupDynamicObject
                                    : CharacterInteractionObject::kGroupEnvironment;
    object.collisionMask = movable
        ? (CharacterInteractionObject::kGroupCharacter |
           CharacterInteractionObject::kGroupEnvironment |
           CharacterInteractionObject::kGroupDynamicObject)
        : 0xFFFFFFFFu;
    object.affordance.applyDefaults(geometry, role);
    if (std::isfinite(massKg) && massKg > 0.0f)
        object.affordance.massKg = massKg;
    return addObject(std::move(object), geometry, outId);
}

bool CharacterInteractionEnvironment::addSphere(
    const std::string& name, CharacterInteractionObjectRole role,
    const glm::vec3& center, float radius, bool movable, float massKg,
    uint32_t* outId) {
    SdfLocalGeometry geometry;
    geometry.type = SdfLocalShapeType::Sphere;
    geometry.radius = std::max(radius, 0.002f);
    CharacterInteractionObject object;
    object.name = name;
    object.role = role;
    object.position = center;
    object.movable = movable;
    object.renderAsDynamicBody = movable;
    object.collisionGroup = movable ? CharacterInteractionObject::kGroupDynamicObject
                                    : CharacterInteractionObject::kGroupEnvironment;
    object.collisionMask = movable
        ? (CharacterInteractionObject::kGroupCharacter |
           CharacterInteractionObject::kGroupEnvironment |
           CharacterInteractionObject::kGroupDynamicObject)
        : 0xFFFFFFFFu;
    object.affordance.applyDefaults(geometry, role);
    if (std::isfinite(massKg) && massKg > 0.0f)
        object.affordance.massKg = massKg;
    return addObject(std::move(object), geometry, outId);
}

bool CharacterInteractionEnvironment::addCylinder(
    const std::string& name, CharacterInteractionObjectRole role,
    const glm::vec3& center, float radius, float halfHeight,
    const glm::quat& orientation, bool movable, float massKg,
    uint32_t* outId) {
    SdfLocalGeometry geometry;
    geometry.type = SdfLocalShapeType::Cylinder;
    geometry.radius = std::max(radius, 0.002f);
    geometry.halfHeight = std::max(halfHeight, 0.002f);
    CharacterInteractionObject object;
    object.name = name;
    object.role = role;
    object.position = center;
    object.orientation = glm::normalize(orientation);
    object.movable = movable;
    object.renderAsDynamicBody = movable;
    object.collisionGroup = movable ? CharacterInteractionObject::kGroupDynamicObject
                                    : CharacterInteractionObject::kGroupEnvironment;
    object.collisionMask = movable
        ? (CharacterInteractionObject::kGroupCharacter |
           CharacterInteractionObject::kGroupEnvironment |
           CharacterInteractionObject::kGroupDynamicObject)
        : 0xFFFFFFFFu;
    object.affordance.applyDefaults(geometry, role);
    if (std::isfinite(massKg) && massKg > 0.0f)
        object.affordance.massKg = massKg;
    return addObject(std::move(object), geometry, outId);
}

bool CharacterInteractionEnvironment::addCapsule(
    const std::string& name, CharacterInteractionObjectRole role,
    const glm::vec3& center, float radius, float halfHeight,
    const glm::quat& orientation, bool movable, float massKg,
    uint32_t* outId) {
    SdfLocalGeometry geometry;
    geometry.type = SdfLocalShapeType::Capsule;
    geometry.radius = std::max(radius, 0.002f);
    geometry.halfHeight = std::max(halfHeight, 0.0f);
    CharacterInteractionObject object;
    object.name = name;
    object.role = role;
    object.position = center;
    object.orientation = glm::normalize(orientation);
    object.movable = movable;
    object.renderAsDynamicBody = movable;
    object.collisionGroup = movable ? CharacterInteractionObject::kGroupDynamicObject
                                    : CharacterInteractionObject::kGroupEnvironment;
    object.collisionMask = movable
        ? (CharacterInteractionObject::kGroupCharacter |
           CharacterInteractionObject::kGroupEnvironment |
           CharacterInteractionObject::kGroupDynamicObject)
        : 0xFFFFFFFFu;
    object.affordance.applyDefaults(geometry, role);
    if (std::isfinite(massKg) && massKg > 0.0f)
        object.affordance.massKg = massKg;
    return addObject(std::move(object), geometry, outId);
}

void CharacterInteractionEnvironment::applyAffordanceJson(
    CharacterInteractionAffordance& a, const geojson::Value& node) {
    if (!node.isObject()) return;
    double number = 0.0;
    if (readNumber(node, "massKg", number) ||
        readNumber(node, "mass", number)) {
        if (std::isfinite(number) && number > 0.0)
            a.massKg = static_cast<float>(number);
    }
    if (readNumber(node, "friction", number))
        a.friction = static_cast<float>(number);
    if (readNumber(node, "compliance", number))
        a.compliance = static_cast<float>(number);
    if (readNumber(node, "maxPushN", number))
        a.maxPushN = static_cast<float>(number);
    if (readNumber(node, "maxGripMassKg", number))
        a.maxGripMassKg = static_cast<float>(number);
    bool flag = false;
    if (documentJsonReadBool(node, "graspable", flag)) a.graspable = flag;
    if (documentJsonReadBool(node, "canSit", flag)) a.canSit = flag;
    if (documentJsonReadBool(node, "canLean", flag)) a.canLean = flag;
    if (documentJsonReadBool(node, "canRestHand", flag)) a.canRestHand = flag;
    if (documentJsonReadBool(node, "stableRestSurface", flag))
        a.stableRestSurface = flag;
    if (documentJsonReadBool(node, "articulated", flag))
        a.articulated = flag;
    if (documentJsonReadBool(node, "hasHandle", flag)) a.hasHandle = flag;
    if (documentJsonReadBool(node, "hasAttachmentPoint", flag))
        a.hasAttachmentPoint = flag;
    std::string familyKey;
    if (readString(node, "graspFamily", familyKey) ||
        readString(node, "preferredGrasp", familyKey) ||
        readString(node, "grasp", familyKey)) {
        CharacterGraspFamily family;
        if (characterGraspFamilyFromKey(familyKey.c_str(), family))
            a.preferredGrasp = family;
    }
    if (const geojson::Value* handle = member(node, "handle");
        handle && handle->isObject()) {
        a.hasHandle = true;
        if (const geojson::Value* local = member(*handle, "local")) {
            glm::vec3 v;
            if (documentJsonReadVec3(local, v)) a.handleLocal = v;
        } else if (const geojson::Value* local2 = member(*handle, "position")) {
            glm::vec3 v;
            if (documentJsonReadVec3(local2, v)) a.handleLocal = v;
        }
        if (const geojson::Value* axis = member(*handle, "axis")) {
            glm::vec3 v;
            if (documentJsonReadVec3(axis, v)) a.handleAxisLocal = v;
        }
        if (readNumber(*handle, "radius", number))
            a.handleRadius = static_cast<float>(number);
        if (readNumber(*handle, "length", number))
            a.handleLength = static_cast<float>(number);
    }
    if (const geojson::Value* attach = member(node, "attachment");
        attach && attach->isObject()) {
        a.hasAttachmentPoint = true;
        if (const geojson::Value* local = member(*attach, "local")) {
            glm::vec3 v;
            if (documentJsonReadVec3(local, v)) a.attachmentLocal = v;
        }
    }
    if (const geojson::Value* hinge = member(node, "hinge");
        hinge && hinge->isObject()) {
        a.articulated = true;
        if (const geojson::Value* point = member(*hinge, "point")) {
            glm::vec3 v;
            if (documentJsonReadVec3(point, v)) a.hingePointLocal = v;
        }
        if (const geojson::Value* axis = member(*hinge, "axis")) {
            glm::vec3 v;
            if (documentJsonReadVec3(axis, v)) a.hingeAxisLocal = v;
        }
        if (readNumber(*hinge, "minDeg", number))
            a.hingeMinDeg = static_cast<float>(number);
        if (readNumber(*hinge, "maxDeg", number))
            a.hingeMaxDeg = static_cast<float>(number);
    }
}

bool CharacterInteractionEnvironment::parseObjectJson(
    const geojson::Value& value, bool dynamicDefault, bool allowSkipGround,
    uint32_t* outId, std::string* error) {
    auto fail = [&](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (!value.isObject()) return fail("object entry is not an object");
    const geojson::Value* interNode = member(value, "interaction");
    if (interNode && interNode->isObject()) {
        bool enabled = true;
        if (documentJsonReadBool(*interNode, "enabled", enabled) && !enabled)
            return true;
    } else if (member(value, "contact") &&
               member(value, "contact")->type == geojson::Value::Type::Bool &&
               !member(value, "contact")->boolean) {
        return true;
    }

    std::string name;
    readString(value, "id", name);
    if (name.empty()) readString(value, "name", name);
    if (name.empty()) readString(value, "objectId", name);
    if (name.empty()) name = "object";

    CharacterInteractionObjectRole role = dynamicDefault
        ? CharacterInteractionObjectRole::Movable
        : CharacterInteractionObjectRole::Generic;
    std::string roleKey;
    if (readString(value, "role", roleKey)) {
        CharacterInteractionObjectRole parsed;
        if (characterInteractionObjectRoleFromKey(roleKey.c_str(), parsed))
            role = parsed;
    }
    if (interNode && interNode->isObject()) {
        if (readString(*interNode, "role", roleKey)) {
            CharacterInteractionObjectRole parsed;
            if (characterInteractionObjectRoleFromKey(roleKey.c_str(), parsed))
                role = parsed;
        }
    }
    if (allowSkipGround &&
        (name == "ground" || name == "floor" ||
         role == CharacterInteractionObjectRole::Ground)) {
        return true;
    }

    std::string shapeName;
    readString(value, "shape", shapeName);
    if (shapeName.empty()) readString(value, "type", shapeName);
    if (shapeName.empty()) return fail("object missing shape: " + name);

    glm::vec3 center(0.0f);
    readVec3(value, "center", center);
    glm::vec3 rotationDeg(0.0f);
    readVec3(value, "rotationDeg", rotationDeg);
    const glm::quat orientation = quatFromEulerDeg(rotationDeg);

    SdfLocalGeometry geometry;
    if (shapeName == "box") {
        glm::vec3 minP(0.0f), maxP(0.0f), half(1.0f);
        if (readVec3(value, "min", minP) && readVec3(value, "max", maxP)) {
            center = 0.5f * (minP + maxP);
            half = 0.5f * (maxP - minP);
        } else if (!readVec3(value, "halfExtents", half)) {
            return fail("box object missing halfExtents/min/max: " + name);
        }
        geometry.type = SdfLocalShapeType::Box;
        geometry.halfExtents = glm::max(glm::abs(half), glm::vec3(0.002f));
    } else if (shapeName == "roundedBox") {
        glm::vec3 half(0.1f);
        if (!readVec3(value, "halfExtents", half))
            return fail("roundedBox object missing halfExtents: " + name);
        double corner = 0.0;
        readNumber(value, "cornerRadius", corner);
        geometry.type = SdfLocalShapeType::RoundedBox;
        geometry.halfExtents = glm::max(glm::abs(half), glm::vec3(0.002f));
        geometry.cornerRadius = static_cast<float>(corner);
    } else if (shapeName == "sphere" || shapeName == "ellipsoid") {
        double radius = 0.0;
        glm::vec3 radii(0.0f);
        if (readNumber(value, "radius", radius) && radius > 0.0) {
            geometry.type = SdfLocalShapeType::Sphere;
            geometry.radius = static_cast<float>(radius);
        } else if (readVec3(value, "radii", radii)) {
            geometry.type = SdfLocalShapeType::Sphere;
            geometry.radius = std::max(
                0.002f, (std::abs(radii.x) + std::abs(radii.y) +
                         std::abs(radii.z)) / 3.0f);
        } else {
            return fail("sphere object missing radius/radii: " + name);
        }
    } else if (shapeName == "cylinder") {
        double radius = 0.0, height = 0.0, halfHeight = 0.0;
        geometry.type = SdfLocalShapeType::Cylinder;
        if (readNumber(value, "radius", radius) && radius > 0.0) {
            geometry.radius = static_cast<float>(radius);
            if (readNumber(value, "halfHeight", halfHeight))
                geometry.halfHeight = static_cast<float>(halfHeight);
            else if (readNumber(value, "height", height))
                geometry.halfHeight = static_cast<float>(0.5 * height);
            else
                geometry.halfHeight = geometry.radius;
        } else {
            glm::vec3 half(1.0f);
            if (!readVec3(value, "halfExtents", half))
                return fail("cylinder object missing radius/height: " + name);
            geometry.radius = std::max(std::abs(half.x), std::abs(half.z));
            geometry.halfHeight = std::abs(half.y);
        }
    } else if (shapeName == "capsule") {
        glm::vec3 a(0.0f), b(0.0f);
        double radius = 0.0;
        geometry.type = SdfLocalShapeType::Capsule;
        if (readVec3(value, "a", a) && readVec3(value, "b", b) &&
            readNumber(value, "radius", radius) && radius > 0.0) {
            center = 0.5f * (a + b);
            const glm::vec3 axis = b - a;
            const float len = glm::length(axis);
            geometry.radius = static_cast<float>(radius);
            geometry.halfHeight = 0.5f * len;
            // Endpoints are authored in world space; use an explicit
            // orientation composed with the document rotation.
            const glm::quat q = rotationFromAxisYTo(axis);
            CharacterInteractionObject obj;
            obj.name = name;
            obj.role = role;
            obj.position = center;
            obj.orientation = glm::normalize(q);
            obj.movable = readBool(value, "movable", dynamicDefault);
            obj.renderAsDynamicBody = dynamicDefault ||
                readBool(value, "renderAsDynamicBody", false);
            obj.collisionGroup = obj.movable
                ? CharacterInteractionObject::kGroupDynamicObject
                : CharacterInteractionObject::kGroupEnvironment;
            obj.collisionMask = obj.movable
                ? (CharacterInteractionObject::kGroupCharacter |
                   CharacterInteractionObject::kGroupEnvironment |
                   CharacterInteractionObject::kGroupDynamicObject)
                : 0xFFFFFFFFu;
            obj.affordance.applyDefaults(geometry, role);
            applyAffordanceJson(obj.affordance, value);
            if (interNode && interNode->isObject())
                applyAffordanceJson(obj.affordance, *interNode);
            double idNumber = 0.0;
            if (readNumber(value, "interactionId", idNumber) ||
                readNumber(value, "objectId", idNumber)) {
                if (idNumber >= 1.0 && idNumber <= 4294967295.0)
                    obj.id = static_cast<uint32_t>(std::llround(idNumber));
            }
            return addObject(std::move(obj), geometry, outId, error);
        }
        double halfHeight = 0.0;
        if (!readNumber(value, "halfHeight", halfHeight) ||
            !readNumber(value, "radius", radius)) {
            return fail("capsule object missing a/b/radius: " + name);
        }
        geometry.type = SdfLocalShapeType::Capsule;
        geometry.radius = static_cast<float>(radius);
        geometry.halfHeight = static_cast<float>(halfHeight);
    } else {
        // Unsupported visual shape (torus/rock/text/csg) is not an
        // interaction collider.
        return true;
    }

    CharacterInteractionObject object;
    object.name = name;
    object.role = role;
    object.position = center;
    object.orientation = orientation;
    object.movable = readBool(value, "movable", dynamicDefault);
    object.renderAsDynamicBody =
        dynamicDefault || readBool(value, "renderAsDynamicBody", false);
    object.collisionGroup = object.movable
        ? CharacterInteractionObject::kGroupDynamicObject
        : CharacterInteractionObject::kGroupEnvironment;
    object.collisionMask = object.movable
        ? (CharacterInteractionObject::kGroupCharacter |
           CharacterInteractionObject::kGroupEnvironment |
           CharacterInteractionObject::kGroupDynamicObject)
        : 0xFFFFFFFFu;
    double number = 0.0;
    if (readNumber(value, "collisionGroup", number) && number >= 0.0)
        object.collisionGroup = static_cast<uint32_t>(number);
    if (readNumber(value, "collisionMask", number) && number >= 0.0)
        object.collisionMask = static_cast<uint32_t>(number);
    if (interNode && interNode->isObject()) {
        bool movableFlag = object.movable;
        if (documentJsonReadBool(*interNode, "movable", movableFlag))
            object.movable = movableFlag;
        if (documentJsonReadBool(*interNode, "renderAsDynamicBody",
                                 object.renderAsDynamicBody)) {}
        object.collisionGroup = object.movable
            ? CharacterInteractionObject::kGroupDynamicObject
            : CharacterInteractionObject::kGroupEnvironment;
    }
    object.affordance.applyDefaults(geometry, role);
    applyAffordanceJson(object.affordance, value);
    if (interNode && interNode->isObject())
        applyAffordanceJson(object.affordance, *interNode);
    if (const geojson::Value* aff = member(value, "affordance");
        aff && aff->isObject())
        applyAffordanceJson(object.affordance, *aff);
    if (readNumber(value, "interactionId", number) ||
        readNumber(value, "objectId", number)) {
        if (number >= 1.0 && number <= 4294967295.0)
            object.id = static_cast<uint32_t>(std::llround(number));
    }
    if (!addObject(std::move(object), geometry, outId, error)) return false;
    return true;
}

bool CharacterInteractionEnvironment::loadSceneObjects(
    const std::vector<geojson::Value>& objects, std::string* error) {
    for (const geojson::Value& value : objects) {
        if (!parseObjectJson(value, false, true, nullptr, error)) return false;
    }
    return true;
}

bool CharacterInteractionEnvironment::loadInteractionConfiguration(
    const geojson::Value* sceneConfiguration, std::string* error) {
    if (!sceneConfiguration || !sceneConfiguration->isObject()) return true;
    const geojson::Value* interaction =
        member(*sceneConfiguration, "interaction");
    if (!interaction || !interaction->isObject()) return true;
    const geojson::Value* objects = member(*interaction, "objects");
    if (!objects) return true;
    if (!objects->isArray()) {
        if (error) *error = "sceneConfiguration.interaction.objects must be an array";
        return false;
    }
    for (const geojson::Value& value : objects->array) {
        if (!parseObjectJson(value, true, true, nullptr, error)) return false;
    }
    return true;
}

bool CharacterInteractionEnvironment::loadSceneFile(
    const std::string& path, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open interaction scene: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    geojson::Value root;
    std::string parseError;
    if (!geojson::parse(ss.str(), root, parseError)) {
        if (error) *error = "invalid scene JSON: " + parseError;
        return false;
    }
    if (!root.isObject()) {
        if (error) *error = "scene JSON root must be an object";
        return false;
    }
    if (const geojson::Value* objs = member(root, "objects");
        objs && objs->isArray()) {
        if (!loadSceneObjects(objs->array, error)) return false;
    }
    const geojson::Value* config = member(root, "sceneConfiguration");
    if (!loadInteractionConfiguration(config, error)) return false;
    return true;
}

SdfRigidBody CharacterInteractionEnvironment::proxyBody(
    const CharacterInteractionObject& object,
    const CharacterInteractionObjectState& state) const {
    SdfRigidBody body;
    body.id = object.id;
    body.geometryId = object.geometryId;
    if (object.movable) {
        body.position = state.position;
        body.orientation = glm::normalize(state.orientation);
        body.linearVelocity = state.linearVelocity;
    } else {
        body.position = object.position;
        body.orientation = glm::normalize(object.orientation);
    }
    body.mass = object.affordance.massKg;
    body.inverseMass = object.movable && body.mass > 1.0e-5f
                           ? 1.0f / body.mass : 0.0f;
    body.friction = object.affordance.friction;
    body.restitution = 0.0f;
    body.isStatic = !object.movable;
    body.isKinematic = false;
    body.collisionGroup = object.collisionGroup;
    body.collisionMask = object.collisionMask;
    body.updateWorldBounds(library_);
    return body;
}

SdfRigidBody CharacterInteractionEnvironment::staticBody(
    const CharacterInteractionObject& object) const {
    CharacterInteractionObjectState state;
    state.id = object.id;
    state.dynamic = false;
    state.position = object.position;
    state.orientation = object.orientation;
    return proxyBody(object, state);
}

void CharacterInteractionEnvironment::worldBounds(
    const CharacterInteractionObject& object,
    const CharacterInteractionObjectState& state, glm::vec3& outMin,
    glm::vec3& outMax) const {
    const SdfRigidBody body = proxyBody(object, state);
    outMin = body.worldBoundsMin;
    outMax = body.worldBoundsMax;
}

float CharacterInteractionEnvironment::evaluateSignedDistance(
    const CharacterInteractionObject& object,
    const CharacterInteractionObjectState& state,
    const glm::vec3& worldPoint, glm::vec3* outNormal) const {
    const glm::vec3 position = object.movable ? state.position
                                              : object.position;
    const glm::quat rotation = glm::normalize(
        object.movable ? state.orientation : object.orientation);
    const float distance =
        library_.evaluateWorld(object.geometryId, position, rotation,
                               worldPoint);
    if (outNormal) {
        const glm::vec3 n = library_.gradientWorld(object.geometryId, position,
                                                   rotation, worldPoint);
        *outNormal = glm::length(n) > 1.0e-6f
                         ? n : glm::vec3(0.0f, 1.0f, 0.0f);
    }
    return distance;
}

void CharacterInteractionEnvironment::closestSurfacePoint(
    const CharacterInteractionObject& object,
    const CharacterInteractionObjectState& state, const glm::vec3& worldPoint,
    glm::vec3& outPoint, glm::vec3& outNormal, float& outDistance) const {
    const SdfRigidBody body = proxyBody(object, state);
    glm::vec3 normal(0.0f, 1.0f, 0.0f);
    outPoint = SdfCollisionDetector::closestPointOnBody(body, library_,
                                                       worldPoint, &normal);
    outNormal = normal;
    outDistance = library_.evaluateWorld(object.geometryId, body.position,
                                         body.orientation, worldPoint);
}

bool CharacterInteractionEnvironment::raycast(
    std::span<const CharacterInteractionObjectState> states,
    const glm::vec3& origin, const glm::vec3& direction, float maxDistance,
    uint32_t excludeId, uint32_t queryMask, uint32_t& outObjectId,
    glm::vec3& outPoint, glm::vec3& outNormal) const {
    outObjectId = 0u;
    const glm::vec3 dir = glm::length(direction) > 1.0e-7f
                              ? glm::normalize(direction)
                              : glm::vec3(0.0f, -1.0f, 0.0f);
    float bestT = maxDistance;
    bool found = false;
    for (const CharacterInteractionObject& object : objects_) {
        if (object.id == excludeId) continue;
        if ((object.collisionGroup & queryMask) == 0u) continue;
        CharacterInteractionObjectState st = findState(states, object);
        if (!object.movable) {
            st.position = object.position;
            st.orientation = object.orientation;
        }
        const SdfRigidBody body = proxyBody(object, st);
        float tEnter = 0.0f, tExit = 0.0f;
        if (!SdfCollisionDetector::rayAabb(origin, dir, body.worldBoundsMin,
                                           body.worldBoundsMax, tEnter, tExit))
            continue;
        if (tEnter >= bestT) continue;
        SdfCollisionDetector::RayHit hit;
        if (SdfCollisionDetector::rayCastBody(body, library_, origin, dir,
                                              bestT, hit)) {
            if (!found || hit.t < bestT) {
                found = true;
                bestT = hit.t;
                outObjectId = object.id;
                outPoint = hit.positionWorld;
                outNormal = hit.normalWorld;
            }
        }
    }
    return found;
}

bool CharacterInteractionEnvironment::supportHeightAt(
    const CharacterGroundSurface& ground,
    std::span<const CharacterInteractionObjectState> states, float x,
    float z, float startY, uint32_t excludeId, float& outHeight,
    uint32_t& outObjectId, glm::vec3& outNormal) const {
    outHeight = ground.heightAt(x, z);
    outObjectId = 0u;
    outNormal = ground.normalAt(x, z);
    bool foundStatic = false;
    for (const CharacterInteractionObject& object : objects_) {
        if (object.id == excludeId) continue;
        if (!object.collideWithEnvironment) continue;
        if ((object.collisionGroup &
             CharacterInteractionObject::kGroupEnvironment) == 0u)
            continue;
        if (object.role == CharacterInteractionObjectRole::Ground) continue;
        CharacterInteractionObjectState st = findState(states, object);
        st.position = object.position;
        st.orientation = object.orientation;
        const SdfRigidBody body = proxyBody(object, st);
        const glm::vec3 origin(x, startY, z);
        const glm::vec3 dir(0.0f, -1.0f, 0.0f);
        float tEnter = 0.0f, tExit = 0.0f;
        if (!SdfCollisionDetector::rayAabb(origin, dir, body.worldBoundsMin,
                                           body.worldBoundsMax, tEnter, tExit))
            continue;
        SdfCollisionDetector::RayHit hit;
        if (!SdfCollisionDetector::rayCastBody(body, library_, origin, dir,
                                               std::max(0.0f, startY + 2.0f),
                                               hit))
            continue;
        if (!foundStatic || hit.positionWorld.y > outHeight) {
            foundStatic = true;
            outHeight = hit.positionWorld.y;
            outObjectId = object.id;
            outNormal = hit.normalWorld;
        }
    }
    return outHeight > -5.0f;
}

