#include "Camera.hpp"
#include <cmath>

namespace gps {

    //Camera constructor
    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp) {
        this->cameraPosition = cameraPosition;
        this->cameraTarget = cameraTarget;
        this->cameraUpDirection = cameraUp;
        this->mode = MODE_WALKING;
		
        this->standHeight = 6.0f;   // eye height when standing (the house is about 21 units tall)
        this->sitHeight = 3.0f;     // eye height when sitting on the floor
        this->eyeHeight = standHeight;
        this->sitting = false;

		this->cameraFrontDirection = glm::normalize(cameraTarget - cameraPosition);
		this->cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, cameraUpDirection));
        
    }

    //return the view matrix, using the glm::lookAt() function
    glm::mat4 Camera::getViewMatrix() {
        return glm::lookAt(cameraPosition, cameraTarget, this->cameraUpDirection);
    }

    //update the camera internal parameters following a camera move event
    void Camera::move(MOVE_DIRECTION direction, float speed, const std::vector<AABB>& colliders) {
        glm::vec3 flatFront = glm::normalize(glm::vec3(cameraFrontDirection.x, 0.0f, cameraFrontDirection.z));
        glm::vec3 delta(0.0f);

        //where we wanna go, without moving yet
        switch (direction) {
            case MOVE_FORWARD:  delta = flatFront * speed; break;
            case MOVE_BACKWARD: delta = -flatFront * speed; break;
            case MOVE_RIGHT:    delta = cameraRightDirection * speed; break;
            case MOVE_LEFT:     delta = -cameraRightDirection * speed; break;
            case MOVE_UP:   if (mode == MODE_FLYING) delta.y = speed; break;
            case MOVE_DOWN: if (mode == MODE_FLYING) delta.y = -speed; break;
        }

        //try x, keep if no collision
		glm::vec3 tryX = cameraPosition + glm::vec3(delta.x, 0.0f, 0.0f);
        if (!collides(tryX, colliders)) {
			cameraPosition.x = tryX.x;
        }

		//try z, keep if no collision
        glm::vec3 tryZ = cameraPosition + glm::vec3(0.0f, 0.0f, delta.z);
        if (!collides(tryZ, colliders)) cameraPosition = tryZ;

		//up/down, non zero only if flying
        cameraPosition.y += delta.y;

        //invisible walls at the edge of the world
        cameraPosition.x = glm::clamp(cameraPosition.x, -62.0f, 62.0f);
        cameraPosition.z = glm::clamp(cameraPosition.z, -62.0f, 62.0f);

        cameraTarget = cameraPosition + cameraFrontDirection;

    }

    // world (x, y, z) -> house space (s, y, q); the house is rotated 45 degrees around Y
    static glm::vec3 toHouseSpace(glm::vec3 p) {
        const float k = 0.70710678f;   // 1 / sqrt(2) = cos 45 = sin 45
        return glm::vec3((p.x - p.z) * k, p.y, (p.x + p.z) * k);
    }

    bool Camera::collides(glm::vec3 p, const std::vector<AABB>& colliders) const {
        float r = 1.0f; //width of player
		float step = 0.3f; //things lower than this are ignored, so the player can step over small obstacles

		//check the player box against all colliders, return true if any overlap
        for (const AABB& b : colliders) {
            glm::vec3 c = b.inHouseSpace ? toHouseSpace(p) : p;   // point in the box's own space

            glm::vec3 pMin(c.x - r, c.y - eyeHeight + step, c.z - r);
            glm::vec3 pMax(c.x + r, c.y + 0.5f, c.z + r);

            bool overlapX = pMin.x <= b.max.x && pMax.x >= b.min.x;
            bool overlapY = pMin.y <= b.max.y && pMax.y >= b.min.y;
            bool overlapZ = pMin.z <= b.max.z && pMax.z >= b.min.z;
            if (overlapX && overlapY && overlapZ) return true;
        }
        return false;
    }

    //update the camera internal parameters following a camera rotate event
    //yaw - camera rotation around the y axis
    //pitch - camera rotation around the x axis
    void Camera::rotate(float pitch, float yaw) {
        // Convert Euler angles (in degrees) to a normalized 3D direction vector
        glm::vec3 front;
        front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
        front.y = sin(glm::radians(pitch));
        front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));

        this->cameraFrontDirection = glm::normalize(front);

        // Recompute right and up vectors so strafing (A/D) stays perpendicular to where you look
        glm::vec3 worldUp = glm::vec3(0.0f, 1.0f, 0.0f);
        this->cameraRightDirection = glm::normalize(glm::cross(this->cameraFrontDirection, worldUp));
        this->cameraUpDirection = glm::normalize(glm::cross(this->cameraRightDirection, this->cameraFrontDirection));

        // Update the point the camera is looking at
        this->cameraTarget = this->cameraPosition + this->cameraFrontDirection;
    }

	void Camera::toggleFlight() {
        if (sitting) {
			sitting = false;
			eyeHeight = standHeight;
		}

        if (mode == MODE_FLYING) {
            mode = MODE_LANDING;
        }
		else {
			mode = MODE_FLYING;
		}
	}

    bool Camera::isFlying() const { return mode == MODE_FLYING; }
    glm::vec3 Camera::getPosition() const { return cameraPosition; }

    void Camera::toggleSit() {
        if (mode == MODE_FLYING) return;            // can't sit in the air
        sitting = !sitting;
        eyeHeight = sitting ? sitHeight : standHeight;
    }

    bool Camera::isSitting() const { return sitting; }

    void Camera::update(float dt, float groundY) {
        if (mode == MODE_FLYING) {
			float minY = groundY + 1.0f;   // don't fly below the ground
            if (cameraPosition.y < minY) {
                cameraPosition.y = minY;
            }
			cameraTarget = cameraPosition + cameraFrontDirection;
            return;
        }

        float targetY = groundY + eyeHeight;
        float k;

        if (mode == MODE_LANDING) {
            k = 1.5f;
        }
        else if (std::abs(targetY - cameraPosition.y) > 0.5f) {
            k = 4.0f;
        }
        else {
            k = 15.0f;
        }
       
        float t = 1.0f - std::exp(-k * dt);
        cameraPosition.y += (targetY - cameraPosition.y) * t;

        if (mode == MODE_LANDING && std::abs(targetY - cameraPosition.y) < 0.05f)
            mode = MODE_WALKING;

        cameraTarget = cameraPosition + cameraFrontDirection;
    }
}
