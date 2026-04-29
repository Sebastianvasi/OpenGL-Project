#include "Camera.hpp"
#include <glm/gtc/constants.hpp>
#include <cmath>

namespace gps {

    Camera::Camera(glm::vec3 cameraPosition,
        glm::vec3 cameraTarget,
        glm::vec3 cameraUp)
    {
        this->cameraPosition = cameraPosition;
        this->cameraTarget = cameraTarget;
        this->worldUpDirection = glm::normalize(cameraUp);

        glm::vec3 front = cameraTarget - cameraPosition;
        if (glm::length(front) < 0.0001f)
            front = glm::vec3(0.0f, 0.0f, -1.0f);

        cameraFrontDirection = glm::normalize(front);

        yaw = glm::degrees(atan2(cameraFrontDirection.z, cameraFrontDirection.x));
        pitch = glm::degrees(asin(glm::clamp(cameraFrontDirection.y, -1.0f, 1.0f)));

        updateCameraVectors();
    }

    glm::mat4 Camera::getViewMatrix()
    {
        return glm::lookAt(cameraPosition,
            cameraPosition + cameraFrontDirection,
            cameraUpDirection);
    }

    void Camera::move(MOVE_DIRECTION direction, float speed)
    {
        if (direction == MOVE_FORWARD)
            cameraPosition += cameraFrontDirection * speed;
        if (direction == MOVE_BACKWARD)
            cameraPosition -= cameraFrontDirection * speed;
        if (direction == MOVE_RIGHT)
            cameraPosition += cameraRightDirection * speed;
        if (direction == MOVE_LEFT)
            cameraPosition -= cameraRightDirection * speed;

        cameraTarget = cameraPosition + cameraFrontDirection;
    }

    void Camera::rotate(float pitchOffset, float yawOffset)
    {
        yaw += yawOffset;
        pitch += pitchOffset;

        if (pitch > 89.0f) pitch = 89.0f;
        if (pitch < -89.0f) pitch = -89.0f;

        updateCameraVectors();
        cameraTarget = cameraPosition + cameraFrontDirection;
    }

    void Camera::updateCameraVectors()
    {
        float yawRad = glm::radians(yaw);
        float pitchRad = glm::radians(pitch);

        glm::vec3 front;
        front.x = cos(pitchRad) * cos(yawRad);
        front.y = sin(pitchRad);
        front.z = cos(pitchRad) * sin(yawRad);

        cameraFrontDirection = glm::normalize(front);
        cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, worldUpDirection));
        cameraUpDirection = glm::normalize(glm::cross(cameraRightDirection, cameraFrontDirection));
    }

    glm::vec3 Camera::getPosition() const
    {
        return cameraPosition;
    }

    void Camera::setPosition(const glm::vec3& position)
    {
        cameraPosition = position;
        cameraTarget = cameraPosition + cameraFrontDirection;
    }

    glm::vec3 Camera::getFrontDirection() const
    {
        return cameraFrontDirection;
    }

    void Camera::setLookAt(const glm::vec3& position, const glm::vec3& target)
    {
        cameraPosition = position;
        cameraTarget = target;

        glm::vec3 front = cameraTarget - cameraPosition;
        if (glm::length(front) < 0.0001f)
            front = glm::vec3(0.0f, 0.0f, -1.0f);

        cameraFrontDirection = glm::normalize(front);

        yaw = glm::degrees(atan2(cameraFrontDirection.z, cameraFrontDirection.x));
        pitch = glm::degrees(asin(glm::clamp(cameraFrontDirection.y, -1.0f, 1.0f)));

        if (pitch > 89.0f) pitch = 89.0f;
        if (pitch < -89.0f) pitch = -89.0f;

        updateCameraVectors();
    }

}
