#include <stdint.h>
#include <math.h>
#include <raylib.h>
#include <raymath.h>

#define W_WIDTH 800
#define W_HEIGHT 600

typedef struct HitInfo {
    Vector3 position;
    Vector3 normal;
    float distance;
    int objectIndex;
} HitInfo;

typedef struct Sphere {
    Vector3 position;
    float radius;

    int materialIndex;
} Sphere;

typedef struct SimpleMaterial {
    Vector4 color;
    float roughness;
    float metallic;
} SimpleMaterial;

typedef struct Scene {
    Sphere* spheres;
    int sphereCount;

    SimpleMaterial* materials;
    int materialCount;
} Scene;

uint32_t frameBuffer[W_WIDTH * W_HEIGHT];
Vector3 rayDirections[W_WIDTH * W_HEIGHT];

Vector3 lightPos = {-1.0f, -1.0f, -1.0f};
Vector3 lightDir = {0};

Camera3D camera = {
    .position = (Vector3){0.0f, 1.5f, 7.0f},
    .fovy = 45.0f,
    .target = (Vector3){0.0f, 0.0f, -1.0f},
    .up = (Vector3){0.0f, 1.0f, 0.0f},
};

SimpleMaterial materials[] = {
    {
        .color = {1.0, 0.0, 1.0, 1.0},
        .roughness = 0.0f,
        .metallic = 0.0f
    },
    {
        .color = {0.2, 0.2, 1.0, 1.0},
        .roughness = 0.1f,
        .metallic = 0.0f
    }
};

Sphere spheres[] = {
    {
        .position = {0.0f, 0.5f, 0.0f},
        .radius = 1.0f,
        .materialIndex = 0
    },
    {
        .position = {0.0f, -101.0f, 0.0f},
        .radius = 100.0f,
        .materialIndex = 1
    }
};

Scene scene = {
    .spheres = spheres,
    .sphereCount = 2,

    .materials = materials,
    .materialCount = 2
};

HitInfo closest_hit(Ray ray, float hitDistance, int objectIndex) {
    HitInfo info = {0};
    info.objectIndex = objectIndex;
    info.distance = hitDistance;

    Sphere sphere = scene.spheres[objectIndex];

    // Calculate hit position and normal in the sphere's local space.
    Vector3 origin = Vector3Subtract(ray.position, sphere.position);
    info.position = Vector3Add(origin, Vector3Scale(ray.direction, hitDistance));
    info.normal = Vector3Normalize(info.position);

    // Transform hit position back to world space by adding the sphere's position.
    info.position = Vector3Add(info.position, sphere.position);

    return info;
}

HitInfo ray_miss(Ray ray) {
    HitInfo info = {0};

    info.objectIndex = -1;
    info.distance = -1;
    
    return info;
}

HitInfo trace_ray(Ray ray) {
    int closestSphere = -1;
    float closestHit = INFINITY;

    for (int i = 0; i < scene.sphereCount; i++) {
        Sphere sphere = scene.spheres[i];

        // Calculate the vector from the ray origin to the sphere center
        Vector3 oc = Vector3Subtract(ray.position, sphere.position);

        // Standard quadratic formula for ray-sphere intersection:
        // a = d . d
        // b = 2 * (oc . d)
        // c = (oc . oc) - r^2
        float a = Vector3DotProduct(ray.direction, ray.direction);
        float b = 2.0f * Vector3DotProduct(oc, ray.direction);
        float c = Vector3DotProduct(oc, oc) - sphere.radius * sphere.radius;

        // Discriminant: d = b^2 - 4ac
        float d = b * b - 4.0f * a * c;
        if (d < 0) continue;

        // Ignore hits behind the camera
        float hit = (-b - sqrtf(d)) / (2.0f * a);
        if (hit > 0.0f && hit < closestHit) {
            closestHit = hit;
            closestSphere = i;
        }
    }

    // If no sphere was hit, return background color (black)
    if (closestSphere == -1)
        return ray_miss(ray);

    return closest_hit(ray, closestHit, closestSphere);
}

Vector4 trace_pixel_color(int x, int y) {
    int idx = y * W_WIDTH + x;
    
    Ray ray = {0};
    ray.position = camera.position;
    ray.direction = rayDirections[idx];

    Vector4 color = {0};
    float multiplier = 1.0f;
    int bounces = 2;

    for (int i = 0; i < bounces; i++) {
        HitInfo hitInfo = trace_ray(ray);
        if (hitInfo.objectIndex == -1) {
            Vector4 skyColor = {0.6f, 0.7f, 0.9f, 1.0f};
            skyColor = Vector4Scale(skyColor, multiplier);
            color = Vector4Add(color, skyColor);
            break;
        }

        // Diffuse lighting + small ambient factor (0.1f) to see the dark side
        float light = fmaxf(Vector3DotProduct(hitInfo.normal, lightDir), 0.1f);

        Sphere closestSphere = scene.spheres[hitInfo.objectIndex];
        SimpleMaterial material = scene.materials[closestSphere.materialIndex];

        Vector4 sphereColor = Vector4Scale(material.color, light);
        sphereColor = Vector4Scale(sphereColor, multiplier);
        sphereColor.w = 1.0f;
        color = Vector4Add(color, sphereColor);

        multiplier *= 0.5f; // Reduce contribution for subsequent bounces.

        // Prepare ray for next bounce
        ray.position = Vector3Add(hitInfo.position, Vector3Scale(hitInfo.normal, 0.001f)); // Offset to prevent self-intersection
        float roughnessFactor = GetRandomValue(0, 100) / 100.0f;
        Vector3 normal = Vector3Scale(Vector3One(), material.roughness * roughnessFactor);
        normal = Vector3Add(hitInfo.normal, normal);
        ray.direction = Vector3Reflect(ray.direction, normal);
    }

    return color;
}

Vector2 ScreenToNDC(int x, int y) {
    Vector2 result = {
        .x = (2.0f * (x + 0.5f) / (W_WIDTH) - 1.0f),
        .y = 1.0f - (2.0f * (y + 0.5f) / (W_HEIGHT))
    };

    return result;
}

uint32_t Vector4ToRGBA(Vector4 vec) {
    // Manual clamp to [0, 1] before scaling to 255
    uint8_t r = (uint8_t)(fminf(fmaxf(vec.x, 0.0f), 1.0f) * 255.0f);
    uint8_t g = (uint8_t)(fminf(fmaxf(vec.y, 0.0f), 1.0f) * 255.0f);
    uint8_t b = (uint8_t)(fminf(fmaxf(vec.z, 0.0f), 1.0f) * 255.0f);
    uint8_t a = (uint8_t)(fminf(fmaxf(vec.w, 0.0f), 1.0f) * 255.0f);

    return (a << 24) | (b << 16) | (g << 8) | r;
}

Matrix view = {0};
Matrix viewInverse = {0};

Matrix projection = {0};
Matrix projectionInverse = {0};

void update_view() {
    view = MatrixLookAt(camera.position, Vector3Add(camera.position, camera.target), camera.up);
    viewInverse = MatrixInvert(view);
}

void update_projection() {
    float near = 0.1f;
    float far = 100.0f;
    float aspect = (float)W_WIDTH / W_HEIGHT;

    projection = MatrixPerspective(camera.fovy*DEG2RAD, aspect, near, far);
    projectionInverse = MatrixInvert(projection);
}

Vector4 Vector4Transform(Vector4 v, Matrix m)
{
    Vector4 result;

    result.x = v.x*m.m0  + v.y*m.m4  + v.z*m.m8  + v.w*m.m12;
    result.y = v.x*m.m1  + v.y*m.m5  + v.z*m.m9  + v.w*m.m13;
    result.z = v.x*m.m2  + v.y*m.m6  + v.z*m.m10 + v.w*m.m14;
    result.w = v.x*m.m3  + v.y*m.m7  + v.z*m.m11 + v.w*m.m15;

    return result;
}

void update_ray_directions() {
    for (int y = 0; y < W_HEIGHT; y++) {
      for (int x = 0; x < W_WIDTH; x++) {
          // 1. Convert pixel coordinates to Normalized Device Coordinates [-1, 1]
          Vector2 ndc = ScreenToNDC(x, y);

          // 2. Un-project: Transform NDC point to View Space
          // We use z=1 to represent a point on the far clip plane
          Vector4 clipPos = {ndc.x, ndc.y, 1.0f, 1.0f};
          Vector4 viewPos = Vector4Transform(clipPos, projectionInverse);

          // 3. Perspective Divide: Convert from homogeneous coordinates to a 3D view-space direction
          Vector3 viewDir = Vector3Normalize(Vector3Scale((Vector3){viewPos.x, viewPos.y, viewPos.z}, 1.0f/viewPos.w));

          // 4. Transform Direction: Convert the view-space direction to World Space
          // We set w=0 to ignore the camera's position (translation) and only apply rotation
          Vector4 viewDir4 = {viewDir.x, viewDir.y, viewDir.z, 0.0f};
          Vector4 worldDir4 = Vector4Transform(viewDir4, viewInverse);

          // Store the final world-space ray direction for this pixel
          rayDirections[x + y * W_WIDTH] = (Vector3){worldDir4.x, worldDir4.y, worldDir4.z};
      }
    }
}

bool mouseActive = false;

bool update_camera(float dt, Camera3D* camera) {
    float speed = 1.0f * dt;
    float rotationSpeed = 0.2f;
    bool cameraMoved = false;

    Vector3 forward = camera->target;
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera->up));

    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        if (!mouseActive) DisableCursor();
        mouseActive = true;
    } else {
        if (mouseActive) EnableCursor();
        mouseActive = false;
    }

    Vector2 mouseDelta = GetMouseDelta();
    
    if (IsKeyDown(KEY_W)) {
        camera->position = Vector3Add(camera->position, Vector3Scale(forward, speed));
        cameraMoved = true;
    }

    if (IsKeyDown(KEY_S)) {
        camera->position = Vector3Add(camera->position, Vector3Scale(forward, -speed));
        cameraMoved = true;
    }

    if (IsKeyDown(KEY_D)) {
        camera->position = Vector3Add(camera->position, Vector3Scale(right, speed));
        cameraMoved = true;
    }

    if (IsKeyDown(KEY_A)) {
        camera->position = Vector3Add(camera->position, Vector3Scale(right, -speed));
        cameraMoved = true;
    }

    if (mouseActive) {
        if (mouseDelta.x != 0 || mouseDelta.y != 0) {
            float pitch = mouseDelta.y * rotationSpeed;
            float yaw = mouseDelta.x * rotationSpeed;

            Quaternion yawRotation = QuaternionFromAxisAngle(camera->up, -yaw * DEG2RAD);
            Quaternion pitchRotation = QuaternionFromAxisAngle(right, -pitch * DEG2RAD);
            Quaternion rotation = QuaternionMultiply(yawRotation, pitchRotation);
            rotation = QuaternionNormalize(rotation);
            
            camera->target = Vector3Normalize(Vector3RotateByQuaternion(forward, rotation));
            cameraMoved = true;
        }
    }

    if (cameraMoved) {
        update_view();
        update_ray_directions();
    }

    return cameraMoved;
}

void update_frame_buffer(Texture2D screenTexture) {
    // update frame buffer.
    for (int y = 0; y < W_HEIGHT; y++) {
        for (int x = 0; x < W_WIDTH; x++) {
            int idx = y * W_WIDTH + x;
            Vector4 pixel = trace_pixel_color(x, y);
            frameBuffer[idx] = Vector4ToRGBA(pixel);
        }
    }

    UpdateTexture(screenTexture, frameBuffer);
}

int main() {
    InitWindow(W_WIDTH, W_HEIGHT, "Raycasting");
    SetTargetFPS(60);

    // Create a texture to hold the frame buffer.
    Image image = GenImageColor(W_WIDTH, W_HEIGHT, BLACK);
    Texture2D screenTexture = LoadTextureFromImage(image);
    UnloadImage(image);
    SetTextureFilter(screenTexture, TEXTURE_FILTER_POINT);

    // Init camera system.
    update_view();
    update_projection();
    update_ray_directions();

    lightDir = Vector3Negate(Vector3Normalize(lightPos));

    // Initial render.
    update_frame_buffer(screenTexture);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        bool cameraMoved = update_camera(dt, &camera);
        if (cameraMoved) {
            // Re-render the frame buffer if the camera moved.
            update_frame_buffer(screenTexture);
        }

        BeginDrawing();
        ClearBackground(BLACK);

        // draw frame buffer.
        DrawTexture(screenTexture, 0, 0, WHITE);
        
        DrawFPS(10, 10);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
