// Generated stand-in physics node for the parts comparison harness.
#ifndef PARTS_CHECK_FAKE_NODE_H
#define PARTS_CHECK_FAKE_NODE_H
#include "Physics/IPhysicsNode.h"
namespace partscheck {
using namespace dice::hfe; using namespace dice::hfe::world;
struct FakeNode : public IPhysicsNode {
    int refs = 1; bool enabled = true; int lod = 0; float underWater = 0.0f;
    IObject* object = 0; Vec3 zero; Vec3 speed; Vec3 pos; Mat4 abs; Mat4 rel; Mat4 prev;
    FakeNode() { zero.x = zero.y = zero.z = 0.0f; speed = zero; pos = zero; abs = Mat4::getIdentity(); rel = abs; prev = abs; }
    virtual ~FakeNode() {}
    virtual void addRef() { ++refs; }
    virtual int getRef() { return refs; }
    virtual int release() { return --refs; }
    virtual void* queryInterface(unsigned int) const { return const_cast<FakeNode*>(this); }
    virtual void setEnabled(bool a0) { enabled = a0; }
    virtual bool getEnabled() const { return enabled; }
    virtual void setIsDamaged(bool a0) {  }
    virtual bool getIsDamaged() const { return false; }
    virtual void setObject(IObject* a0) { object = a0; }
    virtual IObject* getObject() const { return object; }
    virtual void setParent(IPhysicsNode* a0) {  }
    virtual IPhysicsNode* getParent() const { return 0; }
    virtual float getBoundingRadius() const { return 0.0f; }
    virtual const Mat4& getAbsoluteTransformation() const { return abs; }
    virtual void setAbsoluteTransformation(const Mat4& a0) { abs = a0; }
    virtual const Mat4& getRelativeTransformation() const { return rel; }
    virtual const Vec3& getAbsolutePosition() const { return pos; }
    virtual void setAbsolutePosition(const Vec3& a0) { pos = a0; }
    virtual const Mat4& getPrevTransformation() const { return prev; }
    virtual void setPrevTransformation(const Mat4& a0) { prev = a0; }
    virtual void setOldPosition(const Vec3& a0) { pos = a0; }
    virtual const Vec3& getRelativePosition() const { return zero; }
    virtual const Vec3& getPositionalSpeed() const { return speed; }
    virtual const Vec3& getRotationalSpeed() const { return zero; }
    virtual void setPositionalSpeed(const Vec3& a0) { speed = a0; }
    virtual void setRotationalSpeed(const Vec3& a0) {  }
    virtual void addPositionalSpeed(const Vec3& a0) { speed.x += a0.x; speed.y += a0.y; speed.z += a0.z; }
    virtual void addRotationalSpeed(const Vec3& a0) {  }
    virtual void setPositionalAcceleration(const Vec3& a0) {  }
    virtual void setRotationalAcceleration(const Vec3& a0) {  }
    virtual void setPositionalFriction(const Vec3& a0) {  }
    virtual void setRotationalFriction(const Vec3& a0) {  }
    virtual void addSpeedAtAbsolutePosition(const Vec3& a0, const Vec3& a1) {  }
    virtual void addSpeedAtRelativePosition(const Vec3& a0, const Vec3& a1) {  }
    virtual void addAccelerationAtAbsolutePosition(const Vec3& a0, const Vec3& a1) {  }
    virtual void addAccelerationAtRelativePosition(const Vec3& a0, const Vec3& a1) {  }
    virtual void addFrictionAtAbsolutePosition(const Vec3& a0, const Vec3& a1) {  }
    virtual void addPositionalAccelerationToRootParent(const Vec3& a0) {  }
    virtual void addRotationalAccelerationAtAbsolutePosition(const Vec3& a0, const Vec3& a1) {  }
    virtual const Vec3& getTangentSpeed(const Vec3& a0) { return speed; }
    virtual const Vec3& getTangentAcceleration(const Vec3& a0) { return zero; }
    virtual const Vec3& getPositionalAcceleration() const { return zero; }
    virtual const Vec3& getRotationalAcceleration() const { return zero; }
    virtual const Vec3& getPositionalFriction() const { return zero; }
    virtual const Vec3& getRotationalFriction() const { return zero; }
    virtual void updatePhysics(float dt) {  }
    virtual void setDrag(float a0) {  }
    virtual float getDrag() const { return 0.0f; }
    virtual void setDragOffset(const Vec3& a0) {  }
    virtual const Vec3& getDragOffset() const { return zero; }
    virtual void setDragModifier(const Vec3& a0) {  }
    virtual const Vec3& getDragModifier() const { return zero; }
    virtual void setMass(float a0) {  }
    virtual float getMass() const { return 1.0f; }
    virtual void setCenterOfMassOffset(const Vec3& a0) {  }
    virtual const Vec3& getCenterOfMassOffset() const { return zero; }
    virtual void setCenterOfCollisionOffset(const Vec3& a0) {  }
    virtual const Vec3& getCenterOfCollisionOffset() const { return zero; }
    virtual void setInertiaModifier(const Vec3& a0) {  }
    virtual const Vec3& getInertiaModifier() const { return zero; }
    virtual void setGravityModifier(float a0) {  }
    virtual float getGravityModifier() const { return 1.0f; }
    virtual void setHasSeparatePhysicsUpdate(bool a0) {  }
    virtual bool getHasSeparatePhysicsUpdate() const { return false; }
    virtual void setUnderWater(float a0) { underWater = a0; }
    virtual float getUnderWater() const { return underWater; }
    virtual void setUnderwaterYComponent(float a0) {  }
    virtual bool getIsTreadingWater() const { return false; }
    virtual void reset(bool a0) {  }
    virtual bool getIsSleeping() const { return false; }
    virtual void setIsSleeping() {  }
    virtual void setSleepiness(int a0) {  }
    virtual int getSleepiness() const { return 0; }
    virtual void setIsSleepier() {  }
    virtual void setIsAwake() {  }
    virtual bool getIsMobile() const { return true; }
    virtual bool getIsPoint() const { return true; }
    virtual void initLatencyCompensation() {  }
    virtual bool hasLatencyCompensation() { return false; }
    virtual void updateLatencyState() {  }
    virtual const Mat4& getLatencyCompensatedTransformation(float a0, int* a1) { return abs; }
    virtual const Vec3& getAbsolutePositionalSpeed() { return speed; }
    virtual IPhysicsNode* getRootNode() { return this; }
    virtual void setHandleCollisionSpeed(float a0) {  }
    virtual float getHandleCollisionSpeed() const { return 0; }
    virtual const Vec3& getInverseInertia() { return zero; }
    virtual void addRelativeImpulse(const Vec3& a0, const Vec3& a1) {  }
    virtual void setFloaterMod(float a0) {  }
    virtual float getFloaterMod() const { return 0; }
    virtual const Vec3& getLinearIntegrationVelocity() const { return zero; }
    virtual void setLinearIntegrationVelocity(const Vec3& a0) {  }
    virtual const Vec3& getAngularIntegrationVelocity() const { return zero; }
    virtual void setAngularIntegrationVelocity(const Vec3& a0) {  }
    virtual void setTreeCollisionRadius(float a0) {  }
    virtual float getTreeCollisionRadius() const { return 0; }
    virtual void postFrameUpdate() {  }
    virtual void setLocalLinearSpeed(const Vec3& a0) {  }
    virtual const Vec3& getLocalLinearSpeed() const { return zero; }
    virtual void setLocalAngularSpeed(const Vec3& a0) {  }
    virtual const Vec3& getLocalAngularSpeed() const { return zero; }
    virtual void setOtherCollisionLod(int a0) { lod = a0; }
    virtual int getOtherCollisionLod() const { return lod; }
    virtual bool getShouldGravityCompensateOnContact() const { return false; }
    virtual void setHasContact(bool a0) {  }
    virtual bool getHasContact() const { return false; }
    virtual void setIsInAir(bool a0) {  }
    virtual bool getIsInAir() const { return false; }
    virtual void setSleepTimeout(int a0) {  }
    virtual void setIsPlatformPhysics(bool a0) {  }
    virtual bool getIsPlatformPhysics() const { return false; }
};
}
#endif
