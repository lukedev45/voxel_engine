#include "Camera.h"
#include <glm/etc/matrix_transform.hpp>
#include <algorithm>

Camera::Camera(glm::vec3 startPos):
  position(startPos), yaw(-90.0f), pitch(0.0f),
  moveSpeed(5.0f), senstivity(0.1f)
