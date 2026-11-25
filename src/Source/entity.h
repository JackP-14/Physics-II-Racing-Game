#pragma once
#include "Module.h"
class PhysicEntity
{
protected:
	PhysicEntity(PhysBody* _body);

public:
	virtual ~PhysicEntity() = default;

	// Draw the entity at the position of its body
	virtual void Update() = 0;

public:
	PhysBody* body;
};
