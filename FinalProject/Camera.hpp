#ifndef Camera_hpp
#define Camera_hpp

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace gps {

    enum MOVE_DIRECTION { MOVE_FORWARD, MOVE_BACKWARD, MOVE_RIGHT, MOVE_LEFT };

    class Camera {
    public:
        Camera(glm::vec3 cameraPosition,
            glm::vec3 cameraTarget,
            glm::vec3 cameraUp);

        glm::mat4 getViewMatrix();

        void move(MOVE_DIRECTION direction, float speed);
        void rotate(float pitchOffset, float yawOffset);

        glm::vec3 getPosition() const;
        void setPosition(const glm::vec3& position);
        glm::vec3 getFrontDirection() const;

        void setLookAt(const glm::vec3& position, const glm::vec3& target);

    private:
        void updateCameraVectors();

        glm::vec3 cameraPosition;
        glm::vec3 cameraTarget;

        glm::vec3 cameraFrontDirection;
        glm::vec3 cameraRightDirection;
        glm::vec3 cameraUpDirection;
        glm::vec3 worldUpDirection;

        float yaw;
        float pitch;
    };
}

#endif
