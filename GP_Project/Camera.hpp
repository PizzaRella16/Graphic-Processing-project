#ifndef Camera_hpp
#define Camera_hpp

#include <glm/glm.hpp>
#include <glm/gtx/transform.hpp>
#include <vector>

namespace gps {
    
    enum MOVE_DIRECTION { MOVE_FORWARD, MOVE_BACKWARD, MOVE_RIGHT, MOVE_LEFT, MOVE_UP, MOVE_DOWN };
    enum CAMERA_MODE { MODE_FLYING, MODE_LANDING, MODE_WALKING };

    // Axis-aligned bounding box (AABB) for collision detection
    struct AABB {
        glm::vec3 min;
        glm::vec3 max;
        bool inHouseSpace = false;   // true for the house walls (the house is rotated 45 degrees)
    };
    
    class Camera {

    public:
        //Camera constructor
        Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp);
        //return the view matrix, using the glm::lookAt() function
        glm::mat4 getViewMatrix();

        //update the camera internal parameters following a camera move event
        //the camera cannot move through colliders
        void move(MOVE_DIRECTION direction, float speed, const std::vector<AABB>& colliders);

        //update the camera internal parameters following a camera rotate event
        //yaw - camera rotation around the y axis
        //pitch - camera rotation around the x axis
        void rotate(float pitch, float yaw);
        //switch between walking and flying
        void toggleFlight();
        bool isFlying() const;

        //keeps the camera at eye height above the floor (call once per frame)
        void update(float dt, float groundY);

        //true if the player at position p would touch one of the colliders
        bool collides(glm::vec3 p, const std::vector<struct AABB>& colliders) const;
        glm::vec3 getPosition() const;

        //sit down / stand up (lower eye height, no walking)
        void toggleSit();
        bool isSitting() const;
        
    private:
        glm::vec3 cameraPosition;
        glm::vec3 cameraTarget;
        glm::vec3 cameraFrontDirection;
        glm::vec3 cameraRightDirection;
        glm::vec3 cameraUpDirection;
        CAMERA_MODE mode;
        float eyeHeight;

        bool sitting;
        float standHeight;
        float sitHeight;
    };
}

#endif /* Camera_hpp */
