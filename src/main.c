#include <stdint.h>
#include <math.h>
#include <raylib.h>
#include <raymath.h>

#define W_WIDTH 1200
#define W_HEIGHT 720

uint32_t frameBuffer[W_WIDTH * W_HEIGHT];
Vector3 rayDirections[W_WIDTH * W_HEIGHT];

Camera3D camera = {
    .position = (Vector3){0.0f, 0.0f, 3.0f},
    .fovy = 45.0f,
    .target = (Vector3){0.0f, 0.0f, 0.0f},
    .up = (Vector3){0.0f, 1.0f, 0.0f},
};

typedef struct {
    Vector3 position;
    Vector4 color;
    float radius;
} Sphere;

Vector3 lightPos = {-1.0f, -1.0f, -1.0f};

Sphere sphere = {
    .position = {0.0f, 0.0f, 0.0f},
    .color = {1.0, 0.0, 1.0, 1.0},
    .radius = 0.5f
};

unsigned char ToColor(float value)
{
    return (unsigned char)((value + 1.0f) * 127.5f);
}

Vector4 TraceRay(Ray ray) {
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
    if (d < 0)
        return (Vector4) {0, 0, 0, 1}; // No hit (background)

    // Ignore hits behind the camera
    float hit = (-b - sqrtf(d)) / (2.0f * a);
    if (hit < 0) return (Vector4){0, 0, 0, 1};

    Vector3 hitPos = Vector3Add(ray.position, Vector3Scale(ray.direction, hit));
    Vector3 hitNormal = Vector3Normalize(Vector3Subtract(hitPos, sphere.position));

    // Diffuse lighting + small ambient factor (0.1f) to see the dark side
    float light = fmaxf(Vector3DotProduct(hitNormal, lightPos), 0.1f);
    return (Vector4){sphere.color.x * light, sphere.color.y * light, sphere.color.z * light, 1.0f};
}

Vector2 ToNDC(int x, int y) {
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
Matrix viewInvers = {0};

Matrix projection = {0};
Matrix projectionInvers = {0};

void update_view() {
    view = MatrixLookAt(camera.position, camera.target, camera.up);
    viewInvers = MatrixInvert(view);
}

void update_projection() {
    float near = 0.1f;
    float far = 100.0f;
    float aspect = (float)W_WIDTH / W_HEIGHT;

    projection = MatrixPerspective(camera.fovy*DEG2RAD, aspect, near, far);
    projectionInvers = MatrixInvert(projection);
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
          Vector2 ndc = ToNDC(x, y);

          // 2. Un-project: Transform NDC point to View Space
          // We use z=1 to represent a point on the far clip plane
          Vector4 clipPos = {ndc.x, ndc.y, 1.0f, 1.0f};
          Vector4 viewPos = Vector4Transform(clipPos, projectionInvers);

          // 3. Perspective Divide: Convert from homogeneous coordinates to a 3D view-space direction
          Vector3 viewDir = Vector3Normalize(Vector3Scale((Vector3){viewPos.x, viewPos.y, viewPos.z}, 1.0f/viewPos.w));

          // 4. Transform Direction: Convert the view-space direction to World Space
          // We set w=0 to ignore the camera's position (translation) and only apply rotation
          Vector4 viewDir4 = {viewDir.x, viewDir.y, viewDir.z, 0.0f};
          Vector4 worldDir4 = Vector4Transform(viewDir4, viewInvers);

          // Store the final world-space ray direction for this pixel
          rayDirections[x + y * W_WIDTH] = (Vector3){worldDir4.x, worldDir4.y, worldDir4.z};
      }
    }
}

void update_camera(float dt, Camera3D* camera) {
    Vector3 forward = Vector3Normalize(Vector3Subtract(camera->target, camera->position));
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera->up));

    float speed = 1.0f * dt;
    bool moved = false;
    Vector3 moveStep = {0};

    if (IsKeyDown(KEY_W)) {
        moveStep = Vector3Add(moveStep, Vector3Scale(forward, speed));
        moved = true;
    }

    if (IsKeyDown(KEY_S)) {
        moveStep = Vector3Add(moveStep, Vector3Scale(forward, -speed));
        moved = true;
    }

    if (IsKeyDown(KEY_D)) {
        moveStep = Vector3Add(moveStep, Vector3Scale(right, speed));
        moved = true;
    }

    if (IsKeyDown(KEY_A)) {
        moveStep = Vector3Add(moveStep, Vector3Scale(right, -speed));
        moved = true;
    }

    if (moved) {
        // Apply movement to both position and target to keep the camera look direction the same
        camera->position = Vector3Add(camera->position, moveStep);
        camera->target = Vector3Add(camera->target, moveStep);

        update_view();
        update_ray_directions();
    }
}

int main() {
  InitWindow(W_WIDTH, W_HEIGHT, "Raycasting");
  SetTargetFPS(60);

  Image image = GenImageColor(W_WIDTH, W_HEIGHT, BLACK);
  Texture2D screenTexture = LoadTextureFromImage(image);
  UnloadImage(image);
  SetTextureFilter(screenTexture, TEXTURE_FILTER_POINT);

  // Init camera system.
  update_view();
  update_projection();
  update_ray_directions();

  lightPos = Vector3Negate(Vector3Normalize(lightPos));
  
  while (!WindowShouldClose()) {
    float dt = GetFrameTime();

    update_camera(dt, &camera);

    Ray ray = {0};
    ray.position = camera.position;

    // update frame buffer.
    for (int y = 0; y < W_HEIGHT; y++) {
      for (int x = 0; x < W_WIDTH; x++) {
          int idx = y * W_WIDTH + x;
          ray.direction = rayDirections[idx];
          Vector4 pixel = TraceRay(ray);
          frameBuffer[idx] = Vector4ToRGBA(pixel);
      }
    }

    UpdateTexture(screenTexture, frameBuffer);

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
