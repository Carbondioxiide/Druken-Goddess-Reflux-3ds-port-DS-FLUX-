#include <math.h>
#include <stdio.h>
#include "demo.h"
#include "tavern.h"
#include "waves.h"

typedef struct {
  float x, y, z, u, v, light;
} Vertex;
static Vertex *vertices;
enum {
  RIPPLE_VERTS = 40 * 24 * 6,
  FIRE_START = VERTEX_COUNT + 12 + 2 * RIPPLE_VERTS,
  FIRE_COUNT = sizeof(flames) / sizeof(flames[0])
};
static C2D_SpriteSheet fire;
static C2D_SpriteSheet sheet, gallery, counter, pedestals, drunk_border;
static C3D_Tex room_texture;
static C3D_RenderTarget *room_target;
static u32 shader_data[1024];
static DVLB_s *shader;
static shaderProgram_s program;
static C3D_AttrInfo attrs;
static C3D_BufInfo buffers;
static int matrix_location;
static float x, y, heading, pitch;
static bool wave_finished;
static bool dragging;
static touchPosition previous;

void demo_exit(void) {
  if(room_target)
    C3D_RenderTargetDelete(room_target);
  if(room_texture.data)
    C3D_TexDelete(&room_texture);
  if(shader) {
    shaderProgramFree(&program);
    DVLB_Free(shader);
  }
  if(vertices)
    linearFree(vertices);
  if(sheet)
    C2D_SpriteSheetFree(sheet);
  if(gallery)
    C2D_SpriteSheetFree(gallery);
  if(counter)
    C2D_SpriteSheetFree(counter);
  if(fire)
    C2D_SpriteSheetFree(fire);
  if(pedestals)
    C2D_SpriteSheetFree(pedestals);
  if(drunk_border)
    C2D_SpriteSheetFree(drunk_border);
}

bool demo_init(void) {
  sheet = C2D_SpriteSheetLoad("romfs:/tavern.t3x");
  gallery = C2D_SpriteSheetLoad("romfs:/gallery.t3x");
  counter = C2D_SpriteSheetLoad("romfs:/counter.t3x");
  fire = C2D_SpriteSheetLoad("romfs:/flames.t3x");
  pedestals = C2D_SpriteSheetLoad("romfs:/pedestals.t3x");
  drunk_border = C2D_SpriteSheetLoad("romfs:/drunk_border.t3x");
  if(!drunk_border)
    return false;
  C3D_Tex *border = C2D_SpriteSheetGetImage(drunk_border, 0).tex;
  C3D_TexSetFilter(border, GPU_LINEAR, GPU_LINEAR);
  C3D_TexSetWrap(border, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
  vertices = linearAlloc((FIRE_START + 6 * FIRE_COUNT) * sizeof(Vertex));
  if(!sheet || !gallery || !counter || !fire || !pedestals || !vertices)
    return false;
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(fire, 0).tex, GPU_LINEAR, GPU_LINEAR);
  if(C3D_TexInitVRAM(&room_texture, 512, 256, GPU_RGBA8)) {
    C3D_TexSetFilter(&room_texture, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&room_texture, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    room_target = C3D_RenderTargetCreateFromTex(&room_texture, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH16);
  }
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(pedestals, 0).tex, GPU_LINEAR, GPU_LINEAR);
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(gallery, 0).tex, GPU_LINEAR, GPU_LINEAR);
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(counter, 0).tex, GPU_LINEAR, GPU_LINEAR);
  FILE *file = fopen("romfs:/tavern.bin", "rb");
  if(!file)
    return false;
  size_t count = fread(vertices, sizeof(Vertex), VERTEX_COUNT, file);
  fclose(file);
  if(count != VERTEX_COUNT)
    return false;
  file = fopen("romfs:/tavern.shbin", "rb");
  if(!file)
    return false;
  size_t size = fread(shader_data, 1, sizeof(shader_data), file);
  fclose(file);
  if(!size || size == sizeof(shader_data))
    return false;
  shader = DVLB_ParseFile(shader_data, size);
  if(!shader)
    return false;
  shaderProgramInit(&program);
  if(R_FAILED(shaderProgramSetVsh(&program, &shader->DVLE[0])))
    return false;
  matrix_location = shaderInstanceGetUniformLocation(program.vertexShader, "viewProjection");
  AttrInfo_Init(&attrs);
  AttrInfo_AddLoader(&attrs, 0, GPU_FLOAT, 3);
  AttrInfo_AddLoader(&attrs, 1, GPU_FLOAT, 2);
  AttrInfo_AddLoader(&attrs, 2, GPU_FLOAT, 1);
  BufInfo_Init(&buffers);
  return matrix_location >= 0 && BufInfo_Add(&buffers, vertices, sizeof(Vertex), 3, 0x210) >= 0;
}

void demo_reset(void) {
  x = -217 * ROOM_SCALE;
  y = 81 * ROOM_SCALE;
  heading = -0.91f;
  pitch = -0.055f;
  dragging = false;
}

void demo_enter_bar(void) {
  x = 445;
  y = 3;
  heading = -3.14159265f;
  pitch = -.055f;
  dragging = false;
  wave_finished = false;
}

void demo_at_bar(void) {
  x = 0;
  y = 0;
  heading = -1.5707963f;
  pitch = -.07f;
  dragging = false;
}

static float clamp(float value, float limit) {
  return fmaxf(-limit, fminf(limit, value));
}

static float water(int u, int v, int channel, float mx, float my) {
  int a = (v & 63) * 128, b = ((v + 1) & 63) * 128;
  int l = (u & 63) * 2 + channel, r = ((u + 1) & 63) * 2 + channel;
  float top = water_xy[a + l] * (1 - mx) + water_xy[a + r] * mx;
  float bottom = water_xy[b + l] * (1 - mx) + water_xy[b + r] * mx;
  return top * (1 - my) + bottom * my - 128;
}

static float breathing_edge(float x, float y) {
  x = fminf(39.999f, fmaxf(0, x));
  y = fminf(23.999f, fmaxf(0, y));
  int k = (int)y * 41 + (int)x;
  float u = x - (int)x, v = y - (int)y;
  float a = ripple_mask[k] * (1 - u) + ripple_mask[k + 1] * u;
  float b = ripple_mask[k + 41] * (1 - u) + ripple_mask[k + 42] * u;
  return (a * (1 - v) + b * v) / 255.f;
}

void demo_ripple(C2D_Image image, float left, float top, float width, float height, int level, int layer) {
  if(level == 1 && layer)
    return;
  Vertex *start = vertices + VERTEX_COUNT + 12 + layer * RIPPLE_VERTS, *dst = start;
  Vertex rows[2][41];
  C3D_Mtx view, projection;
  C2D_ViewSave(&view);
  left = left * view.r[0].x + view.r[0].w;
  top = top * view.r[1].y + view.r[1].w;
  width *= view.r[0].x;
  height *= view.r[1].y;
  const Tex3DS_SubTexture *sub = image.subtex;
  int preset = level > 2 ? 2 : level;
  static float phase, seconds;
  if(layer == 0) {
    seconds = (osGetTime() % 400000) * .001f;
    phase = seconds * 64 * ripple_levels[preset].speed;
  }
  float radius = .8f + .1f * sinf(seconds * 6.283185f * .4f);
  int tick = (int)floorf(phase);
  float mix = phase - tick;
  for(int j = 0; j <= 24; j++) {
    Vertex *row = rows[j & 1], *above = rows[1 - (j & 1)];
    for(int i = 0; i <= 40; i++) {
      float edge = ripple_mask[j * 41 + i] / 255.f;
      float amount = edge * ripple_levels[preset].amount;
      float mx = mix + (i & 1) * .5f, my = mix + (j & 1) * .5f;
      int sx = i / 2 + tick + (int)mx, sy = j / 2 + tick + (int)my;
      mx -= (int)mx;
      my -= (int)my;
      float nx = water(sx, sy, 0, mx, my) / 128.f;
      float ny = water(sx, sy, 1, mx, my) / 128.f;
      float dx = nx * amount * 512;
      float dy = ny * amount * 320;
      float light = 1 - edge * (preset ? .82f : .45f);
      if(level == 1) {
        float mask = breathing_edge(20 + (i - 20 + nx * 2) / radius, 12 + (j - 12 + ny * 1.2f) / radius);
        float strength = mask * edge * ripple_levels[1].amount;
        dx = nx * 175 * strength;
        dy = ny * 110 * strength;
        light = 1 - .28f * mask;
      }
      float px = fmaxf(left, fminf(left + width, i * 10.f));
      float py = fmaxf(top, fminf(top + height, j * 10.f));
      float u = fminf(width - .5f, fmaxf(.5f, px - left + dx)) / width;
      float v = fminf(height - .5f, fmaxf(.5f, py - top + dy)) / height;
      row[i] = (Vertex){
        px, py, 0, sub->left + u * (sub->right - sub->left), sub->top + v * (sub->bottom - sub->top), light};
      if(!i || !j || px <= row[i - 1].x || py <= above[i].y)
        continue;
      int k = j * 41 + i;
      if(level != 1 && !(ripple_mask[k] | ripple_mask[k - 1] | ripple_mask[k - 41] | ripple_mask[k - 42]))
        continue;
      *dst++ = above[i - 1];
      *dst++ = above[i];
      *dst++ = row[i];
      *dst++ = above[i - 1];
      *dst++ = row[i];
      *dst++ = row[i - 1];
    }
  }
  if(dst == start)
    return;
  C2D_Flush();
  Mtx_OrthoTilt(&projection, 0, 400, 240, 0, -1, 1, true);
  C3D_BindProgram(&program);
  C3D_SetAttrInfo(&attrs);
  C3D_SetBufInfo(&buffers);
  C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, matrix_location, &projection);
  C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
  C3D_CullFace(GPU_CULL_NONE);
  for(int i = 0; i < 6; i++)
    C3D_TexEnvInit(C3D_GetTexEnv(i));
  C3D_TexEnv *env = C3D_GetTexEnv(0);
  C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
  C3D_TexEnvSrc(env, C3D_Alpha, GPU_TEXTURE0, GPU_CONSTANT, 0);
  C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
  C3D_TexEnvColor(env, C2D_Color32(255, 255, 255, level == 1 ? 255 : layer ? 48 : 244));
  C3D_TexBind(0, image.tex);
  C3D_DrawArrays(GPU_TRIANGLES, start - vertices, dst - start);
  if(level == 1) {
    Vertex *veil = start + RIPPLE_VERTS;
    Vertex *out = veil;
    for(int j = 0; j <= 24; j++) {
      Vertex *row = rows[j & 1], *above = rows[1 - (j & 1)];
      for(int i = 0; i <= 40; i++) {
        float x = i * .34f + phase * .5f, y = j * .34f + phase * .5f;
        int a = floorf(x), b = floorf(y);
        float nx = water(a, b, 0, x - a, y - b) / 128.f;
        float ny = water(a, b, 1, x - a, y - b) / 128.f;
        x = i * .53f + ny * 4 - phase * .25f;
        y = j * .53f - nx * 4 - phase * .25f;
        a = floorf(x);
        b = floorf(y);
        float curl = water(a, b, 1, x - a, y - b) / 128.f;
        float u = (i - 20) / 40.f, v = (j - 12) / 24.f;
        float flow = .55f * nx + .45f * ny + .35f * curl;
        float density = clamp((u * u + v * v - .065f) * 5, 1);
        density = fmaxf(0, density);
        float zoom = 1.18f + .3f * (.8f - radius) + density * .35f * flow;
        float shade = .48f + .46f * sinf(12 * flow + 5 * nx + 2 * ny);
        row[i] = (Vertex){i * 10.f, j * 10.f, 0, .5f + u * zoom + ny * density * .12f,
          .5f - v * zoom + nx * density * .12f, shade};
        if(!i || !j)
          continue;
        *out++ = above[i - 1];
        *out++ = above[i];
        *out++ = row[i];
        *out++ = above[i - 1];
        *out++ = row[i];
        *out++ = row[i - 1];
      }
    }
    C3D_TexEnvSrc(env, C3D_RGB, GPU_CONSTANT, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvColor(env, C2D_Color32(77, 16, 36, 149));
    C3D_DirtyTexEnv(env);
    C3D_TexBind(0, C2D_SpriteSheetGetImage(drunk_border, 0).tex);
    C3D_DrawArrays(GPU_TRIANGLES, veil - vertices, out - veil);
  }
  C2D_Prepare();
  const C3D_FrameBuf *fb = C3D_GetFrameBuf();
  C2D_SceneSize(fb->width, fb->height, true);
  C2D_ViewRestore(&view);
}

static void move(float dx, float dy) {
  float px = x + dx, py = y + dy;
  for(unsigned i = 0; i < sizeof(barriers) / sizeof(barriers[0]); ++i) {
    const float *a = barriers[i];
    float u = a[2] - a[0], v = a[3] - a[1];
    float t = ((px - a[0]) * u + (py - a[1]) * v) / (u * u + v * v);
    t = fmaxf(0, fminf(1, t));
    float rx = px - a[0] - t * u, ry = py - a[1] - t * v;
    float d2 = rx * rx + ry * ry;
    if(d2 < 18 * 18) {
      if(d2 < .001f)
        return;
      float push = 18 / sqrtf(d2) - 1;
      px += push * rx;
      py += push * ry;
    }
  }
  x = px;
  y = py;
}

void demo_update(u32 held, float seconds) {
  seconds = fminf(seconds, .05f);
  if(held & (KEY_DLEFT | KEY_Y))
    heading -= 1.65f * seconds;
  if(held & (KEY_DRIGHT | KEY_A))
    heading += 1.65f * seconds;
  if(held & (KEY_DUP | KEY_X))
    pitch += .9f * seconds;
  if(held & (KEY_DDOWN | KEY_B))
    pitch -= .9f * seconds;
  if(held & KEY_TOUCH) {
    touchPosition now;
    hidTouchRead(&now);
    if(dragging) {
      heading += clamp((int)now.px - previous.px, 45) * .0105f;
      pitch -= clamp((int)now.py - previous.py, 45) * .006f;
    }
    previous = now;
  }
  dragging = (held & KEY_TOUCH) != 0;
  pitch = fminf(1.38f, fmaxf(-.95f, pitch));
  circlePosition pad;
  hidCircleRead(&pad);
  float len = hypotf(pad.dx, pad.dy);
  if(len < 15)
    return;
  float step = seconds * 150 / fmaxf(150, len);
  float c = cosf(heading), s = sinf(heading);
  move(step * (c * pad.dy - s * pad.dx), step * (s * pad.dy + c * pad.dx));
}

bool demo_at_entrance(void) {
  return fabsf(x - 690 * ROOM_SCALE) < 90 * ROOM_SCALE && fabsf(y + 115 * ROOM_SCALE) < 90 * ROOM_SCALE;
}

bool demo_near_femme(void) {
  return (fabsf(x) < 96 && y >= -90 && y < 28) || hypotf(x, y - FAM_Y) < 110;
}

bool demo_shoulder(float *sx, float *sy, float *scale) {
  if(x <= 397 * ROOM_SCALE)
    wave_finished = true;
  if(wave_finished)
    return false;
  float dx = -x, dy = FAM_Y - y, dz = 132 - 157;
  float ahead = dx * cosf(heading) + dy * sinf(heading);
  float depth = ahead * cosf(pitch) + dz * sinf(pitch);
  if(depth < 40 || depth > 470)
    return false;
  *scale = 120 / tanf(C3D_AngleFromDegrees(29)) / depth;
  *sx = 200 + *scale * (dy * cosf(heading) - dx * sinf(heading) - 18);
  *sy = 120 - *scale * (dz * cosf(pitch) - ahead * sinf(pitch));
  return *sx > 0 && *sx < 460 && *sy > 0 && *sy < 300;
}

int demo_focus(unsigned mask) {
  int best = -1;
  float score = .88f;
  for(int i = 0; i <= BACKROOM_DOOR; i++)
    if(mask & (1u << i)) {
      float dx = spots[i].x - x, dy = spots[i].y - y, dz = spots[i].z - 157;
      float d = hypotf(hypotf(dx, dy), dz);
      float aim = ((dx * cosf(heading) + dy * sinf(heading)) * cosf(pitch) + dz * sinf(pitch)) / fmaxf(d, 1);
      if(d < (i >= RESTROOM_DOOR ? 150 : 235) && aim > score) {
        best = i;
        score = aim;
      }
    }
  return best;
}

static void outline(int i, const C3D_Mtx *vp, C3D_TexEnv *env, bool focus) {
  int first = spots[i].first, count = spots[i].count;
  bool art = first >= GALLERY_START && first < GALLERY_END;
  bool on_counter = first >= GALLERY_END && first < COUNTER_END;
  C3D_TexBind(0, C2D_SpriteSheetGetImage(art ? gallery : on_counter ? counter : sheet, 0).tex);
  C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_COLOR);
  C3D_TexEnvSrc(env, C3D_RGB, GPU_CONSTANT, 0, 0);
  C3D_TexEnvFunc(env, C3D_RGB, GPU_REPLACE);
  C3D_TexEnvColor(env, focus ? C2D_Color32(255, 66, 236, 255) : C2D_Color32(161, 202, 255, 255));
  C3D_DirtyTexEnv(env);
  for(int j = 0; j < 4; j++) {
    C3D_Mtx shifted = *vp;
    int axis = j / 2;
    float extent = room_target ? (axis ? 120 : 200) : (axis ? 200 : 120);
    float amount = (focus ? 3.5f : 2.25f) * (j % 2 ? -1 : 1) / extent;
    shifted.r[axis] = FVec4_Add(vp->r[axis], FVec4_Scale(vp->r[3], amount));
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, matrix_location, &shifted);
    C3D_DrawArrays(GPU_TRIANGLES, first, count);
  }
  C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
  C3D_TexEnvFunc(env, C3D_RGB, GPU_MODULATE);
  C3D_DirtyTexEnv(env);
  C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, matrix_location, vp);
  C3D_DrawArrays(GPU_TRIANGLES, first, count);
  C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
}

static void place_key(int id, float cx, float cy) {
  static const float trays[][3] = {{-96.683f, -128.591f, 136.f}, {-80.023f, -155.f, 150.63f}};
  float px = trays[id][0] * ROOM_SCALE, py = trays[id][1] * ROOM_SCALE;
  float angle = atan2f(py - cy, px - cx);
  for(int i = 0; i < 6; i++) {
    int right = i == 1 || i == 2 || i == 4, top = i == 2 || i == 4 || i == 5;
    float side = (right ? 6.f : -6.f);
    float offset = (.939693f * side + .342020f * 24 * top) * ROOM_SCALE;
    float rise = .939693f * 24 * top - .342020f * side;
    vertices[VERTEX_COUNT + id * 6 + i] = (Vertex){px - sinf(angle) * offset, py + cosf(angle) * offset,
      (trays[id][2] + rise) * ROOM_SCALE, .5f * (id + right), top, 1};
  }
}

void demo_seated_keys(unsigned mask, float x, float y, float scale) {
  C2D_ImageTint shade;
  C2D_PlainImageTint(&shade, C2D_Color32(0, 0, 0, 255), .52f);
  for(int i = 1; i >= 0; i--)
    if(mask & (1u << i)) {
      Tex3DS_SubTexture sub = {128, 256, i * .5f, 1, (i + 1) * .5f, 0};
      C2D_Image key = {C2D_SpriteSheetGetImage(pedestals, 0).tex, &sub};
      float size = scale * (i ? 44 : 49) / 256.f;
      C2D_DrawImageAtRotated(
        key, x + scale * (i ? 79 : 37), y + scale * (i ? 134 : 160), 0, .349066f, &shade, size, size);
    }
}

static void place_flames(float c, float s) {
  float time = (osGetTime() % 1000) * .001f;
  Vertex *dst = vertices + FIRE_START;
  for(int j = 0; j < FIRE_COUNT; j++) {
    int frame = (int)((time + flames[j].phase) * 12) % 12;
    for(int i = 0; i < 6; i++) {
      int right = i == 1 || i == 2 || i == 4, top = i == 2 || i == 4 || i == 5;
      float side = (right ? 240 : -240) * flames[j].size;
      *dst++ = (Vertex){flames[j].x - s * side, flames[j].y + c * side,
        flames[j].z + (top ? 70 : -410) * flames[j].size, (frame % 4 + right) * .25f,
        1 - (frame / 4 + 1 - top) * .25f, 1};
    }
  }
}

void demo_draw(
  C3D_RenderTarget *top, unsigned mask, int encounter, bool look_down, unsigned keys, int level) {
  float cx = x, cy = y;
  float eye = 157, yaw = heading, tilt = pitch;
  int focus = encounter < 0 ? demo_focus(mask) : encounter;
  if(encounter >= 0) {
    if(encounter == 7) {
      focus = 8;
      cx = spots[8].x;
      cy = spots[8].y + 112;
      eye = spots[8].z;
    } else if(encounter == 0) {
      cx = spots[0].x + 54;
      cy = spots[0].y + 99;
    } else if(encounter == 1) {
      eye = 66;
      cx = spots[1].x;
      cy = spots[1].y + 87;
    }
    float dx = spots[focus].x - cx, dy = spots[focus].y - cy;
    yaw = atan2f(dy, dx);
    tilt = atan2f(spots[focus].z - eye, hypotf(dx, dy));
  }
  if(look_down)
    tilt = -1.04719755f;
  float c = cosf(yaw), s = sinf(yaw), cp = cosf(tilt), sp = sinf(tilt);
  C3D_Mtx view, projection, vp;
  view.r[0] = FVec4_New(-s, c, 0, s * cx - c * cy);
  view.r[1] = FVec4_New(-c * sp, -s * sp, cp, sp * (c * cx + s * cy) - cp * eye);
  view.r[2] = FVec4_New(-c * cp, -s * cp, -sp, cp * (c * cx + s * cy) + sp * eye);
  view.r[3] = FVec4_New(0, 0, 0, 1);
  if(room_target)
    Mtx_Persp(&projection, C3D_AngleFromDegrees(58), C3D_AspectRatioTop, 4, 2300, false);
  else
    Mtx_PerspTilt(&projection, C3D_AngleFromDegrees(58), C3D_AspectRatioTop, 4, 2300, false);
  Mtx_Multiply(&vp, &projection, &view);
  float r = atan2f(FAM_Y - y, -x);
  for(int i = 0; i < 6; ++i) {
    Vertex *v = vertices + VERTEX_COUNT - 6 + i;
    float offset = (i == 1 || i == 2 || i == 4) ? 49 : -49;
    v->x = -sinf(r) * offset;
    v->y = FAM_Y + cosf(r) * offset;
  }
  for(int i = 0; i < 2; i++)
    if(keys & (1u << i))
      place_key(i, cx, cy);
  place_flames(c, s);
  C2D_Flush();
  if(room_target) {
    C3D_RenderTargetClear(room_target, C3D_CLEAR_ALL, C2D_Color32(9, 6, 15, 255), 0);
    C3D_FrameDrawOn(room_target);
  }
  C3D_BindProgram(&program);
  C3D_SetAttrInfo(&attrs);
  C3D_SetBufInfo(&buffers);
  C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, matrix_location, &vp);
  C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
  C3D_CullFace(GPU_CULL_NONE);
  C3D_AlphaTest(true, GPU_GREATER, 100);
  for(int i = 0; i < 6; ++i)
    C3D_TexEnvInit(C3D_GetTexEnv(i));
  C3D_TexEnv *env = C3D_GetTexEnv(0);
  C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
  C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
  const int batch = 48000;
  const int bounds[] = {
    0, GALLERY_START, GALLERY_END, COUNTER_RIGHT_END, COUNTER_LEFT_END, COUNTER_END, VERTEX_COUNT};
  C2D_SpriteSheet pages[] = {sheet, gallery, counter, counter, counter, sheet};
  for(int i = 0; i < 6; ++i) {
    if(i == 2 || i == 3) {
      float dx = (i == 2 ? 250 : -255) * ROOM_SCALE - cx, dy = -142 * ROOM_SCALE - cy,
            dz = 160 * ROOM_SCALE - eye;
      float forward = c * dx + s * dy, depth = cp * forward + sp * dz;
      float radius = (i == 2 ? 112 : 180) * ROOM_SCALE;
      if(depth < -radius || fabsf(c * dy - s * dx) > .925f * depth + 1.37f * radius ||
        fabsf(cp * dz - sp * forward) > .555f * depth + 1.15f * radius)
        continue;
    }
    C3D_TexBind(0, C2D_SpriteSheetGetImage(pages[i], 0).tex);
    for(int first = bounds[i]; first < bounds[i + 1]; first += batch) {
      int remaining = bounds[i + 1] - first;
      C3D_DrawArrays(GPU_TRIANGLES, first, remaining < batch ? remaining : batch);
    }
  }
  if(keys) {
    C3D_TexBind(0, C2D_SpriteSheetGetImage(pedestals, 0).tex);
    for(int i = 0; i < 2; i++)
      if(keys & (1u << i))
        C3D_DrawArrays(GPU_TRIANGLES, VERTEX_COUNT + 6 * i, 6);
  }
  if(encounter >= 0) {
    if(mask & (1u << encounter))
      outline(focus, &vp, env, true);
  } else
    for(int i = 0; i <= BACKROOM_DOOR; i++)
      if(mask & (1u << i)) {
        if(i >= RESTROOM_DOOR && i != focus)
          continue;
        float dx = spots[i].x - x, dy = spots[i].y - y;
        if(dx * c + dy * s > 0 && hypotf(dx, dy) < 720)
          outline(i, &vp, env, i == focus);
      }
  C3D_AlphaTest(false, GPU_ALWAYS, 0);
  C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);
  C3D_TexBind(0, C2D_SpriteSheetGetImage(fire, 0).tex);
  C3D_DrawArrays(GPU_TRIANGLES, FIRE_START, 6 * FIRE_COUNT);
  C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
  C2D_Prepare();
  if(room_target) {
    C2D_SceneBegin(top);
    C2D_ViewReset();
    Tex3DS_SubTexture full = {512, 256, 0, 1, 1, 0};
    C2D_Image room = {&room_texture, &full};
    C2D_DrawImageAt(room, 0, 0, 0, NULL, 400.f / 512, 240.f / 256);
    if(level >= 0)
      demo_ripple(room, 0, 0, 400, 240, level, 0);
  }
}
