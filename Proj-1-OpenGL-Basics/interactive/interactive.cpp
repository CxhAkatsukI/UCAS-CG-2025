#include <GL/glut.h>
#include <iostream>
#include <math.h>
#include <vector>

const float PI = 3.1415926535f;

// --- State Enumerations ---
enum ShapeType { SHAPE_NONE, SHAPE_LINE, SHAPE_RECT, SHAPE_TRIANGLE };
enum ColorType { COLOR_RED, COLOR_GREEN, COLOR_BLUE };

// --- Global State Variables ---
ShapeType currentShape = SHAPE_LINE;
ColorType currentColor = COLOR_RED;

// Mouse interaction variables
bool isDragging = false;
int startX, startY;
int endX, endY;
int winWidth = 500, winHeight = 500;

// Structure to store drawn shapes
struct DrawnShape {
  ShapeType type;
  ColorType color;
  int x1, y1, x2, y2;
};
std::vector<DrawnShape> shapes; // List of history shapes

// --- XP Logo Drawing Helpers ---
void setXPColor(int quadrant, float intensity) {
  switch (quadrant) {
  case 0:
    glColor3f(0.95f * intensity, 0.31f * intensity, 0.13f * intensity);
    break;
  case 1:
    glColor3f(0.49f * intensity, 0.73f * intensity, 0.06f * intensity);
    break;
  case 2:
    glColor3f(0.00f * intensity, 0.66f * intensity, 0.91f * intensity);
    break;
  case 3:
    glColor3f(0.98f * intensity, 0.73f * intensity, 0.02f * intensity);
    break;
  }
}

void drawWavePart(float xStart, float xEnd, float yOffset, int quadrant) {
  int segments = 20;
  float dx = (xEnd - xStart) / segments;
  glBegin(GL_QUAD_STRIP);
  for (int i = 0; i <= segments; i++) {
    float x = xStart + i * dx;
    // Sine wave math for flag ripple effect
    float waveHeight = -sin(x * 10.0f) * 0.05f;
    float yTop = yOffset + waveHeight + 0.07f;
    float yBot = yOffset + waveHeight - 0.06f;

    setXPColor(quadrant, 1.1f);
    glVertex2f(x, yTop);
    setXPColor(quadrant, 0.85f);
    glVertex2f(x, yBot);
  }
  glEnd();
}

void drawXPLogo() {
  glEnable(GL_LINE_SMOOTH);
  glEnable(GL_POLYGON_SMOOTH);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  glPushMatrix();
  glTranslatef(0.0f, 0.2f, 0.0f);
  glRotatef(5.0f, 0.0f, 0.0f, 1.0f);

  // Apply shear matrix manually (Skew X by Y)
  float k = 0.45f;
  float shearMatrix[16] = {1.0f, 0.0f, 0.0f, 0.0f, k,    1.0f, 0.0f, 0.0f,
                           0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
  glMultMatrixf(shearMatrix);
  glScalef(0.85f, 1.0f, 1.0f);

  float gap = 0.015f;
  drawWavePart(-0.20f, -gap, 0.12f, 0);
  drawWavePart(gap, 0.20f, 0.12f, 1);
  drawWavePart(-0.20f, -gap, -0.03f, 2);
  drawWavePart(gap, 0.20f, -0.03f, 3);

  glPopMatrix();
  glDisable(GL_BLEND); // Disable blend to avoid affecting other drawing
}

void drawBackgroundComputer() {
  // Draw monitor frame
  glColor3f(0.8f, 0.8f, 0.8f);
  glRectf(-0.6f, 0.6f, 0.6f, -0.2f);

  // Draw border outline
  glColor3f(0.0f, 0.0f, 0.0f);
  glLineWidth(2.0f);
  glBegin(GL_LINE_LOOP);
  glVertex2f(-0.6f, 0.6f);
  glVertex2f(0.6f, 0.6f);
  glVertex2f(0.6f, -0.2f);
  glVertex2f(-0.6f, -0.2f);
  glEnd();

  // Draw screen background (black)
  glColor3f(0.0f, 0.0f, 0.0f);
  glRectf(-0.5f, 0.5f, 0.5f, -0.1f);

  // Draw stand
  glColor3f(0.3f, 0.3f, 0.3f);
  glRectf(-0.1f, -0.2f, 0.1f, -0.3f);
  glRectf(-0.25f, -0.3f, 0.25f, -0.4f);

  // Draw Logo
  drawXPLogo();
}

// --- Core Drawing & Interaction Logic ---

// Convert pixel coordinates to OpenGL space (-1.0 to 1.0)
float pixelToGL_X(int x) { return (float)x / (winWidth / 2) - 1.0f; }
float pixelToGL_Y(int y) { return 1.0f - (float)y / (winHeight / 2); }

void applyColor(ColorType c) {
  switch (c) {
  case COLOR_RED:
    glColor3f(1.0f, 0.0f, 0.0f);
    break;
  case COLOR_GREEN:
    glColor3f(0.0f, 1.0f, 0.0f);
    break;
  case COLOR_BLUE:
    glColor3f(0.0f, 0.0f, 1.0f);
    break;
  }
}

// Generic function to draw a single shape
void drawSingleShape(ShapeType type, float x1, float y1, float x2, float y2) {
  switch (type) {
  case SHAPE_LINE:
    glBegin(GL_LINES);
    glVertex2f(x1, y1);
    glVertex2f(x2, y2);
    glEnd();
    break;
  case SHAPE_RECT:
    glRectf(x1, y1, x2, y2);
    break;
  case SHAPE_TRIANGLE:
    glBegin(GL_TRIANGLES);
    glVertex2f(x1, y2);            // Bottom left
    glVertex2f(x2, y2);            // Bottom right
    glVertex2f((x1 + x2) / 2, y1); // Top (simple isosceles logic)
    glEnd();
    break;
  }
}

void display() {
  glClear(GL_COLOR_BUFFER_BIT);

  // 1. Draw static background
  drawBackgroundComputer();

  // 2. Draw history shapes
  for (const auto &shape : shapes) {
    applyColor(shape.color);
    drawSingleShape(shape.type, pixelToGL_X(shape.x1), pixelToGL_Y(shape.y1),
                    pixelToGL_X(shape.x2), pixelToGL_Y(shape.y2));
  }

  // 3. Draw current dragging shape (preview)
  if (isDragging) {
    applyColor(currentColor);
    drawSingleShape(currentShape, pixelToGL_X(startX), pixelToGL_Y(startY),
                    pixelToGL_X(endX), pixelToGL_Y(endY));
  }

  glFlush();
}

// Menu callback function
void processMenuEvents(int option) {
  switch (option) {
  case 1:
    currentShape = SHAPE_LINE;
    break;
  case 2:
    currentShape = SHAPE_RECT;
    break;
  case 3:
    currentShape = SHAPE_TRIANGLE;
    break;
  case 4:
    currentColor = COLOR_RED;
    break;
  case 5:
    currentColor = COLOR_GREEN;
    break;
  case 6:
    currentColor = COLOR_BLUE;
    break;
  case 7:
    shapes.clear();
    isDragging = false;
    break; // Clear canvas
  }
  glutPostRedisplay();
}

// Initialize right-click menu
void createMenu() {
  int shapeMenu = glutCreateMenu(processMenuEvents);
  glutAddMenuEntry("Line", 1);
  glutAddMenuEntry("Rectangle", 2);
  glutAddMenuEntry("Triangle", 3);

  int colorMenu = glutCreateMenu(processMenuEvents);
  glutAddMenuEntry("Red", 4);
  glutAddMenuEntry("Green", 5);
  glutAddMenuEntry("Blue", 6);

  int mainMenu = glutCreateMenu(processMenuEvents);
  glutAddSubMenu("Shapes", shapeMenu);
  glutAddSubMenu("Colors", colorMenu);
  glutAddMenuEntry("Clear All", 7);

  glutAttachMenu(GLUT_RIGHT_BUTTON);
}

// Mouse click handler
void mouseClick(int button, int state, int x, int y) {
  if (button == GLUT_LEFT_BUTTON) {
    if (state == GLUT_DOWN) {
      isDragging = true;
      startX = x;
      startY = y;
      endX = x;
      endY = y;
    } else if (state == GLUT_UP) {
      if (isDragging) { // Only save shape if dragging occurred
        isDragging = false;
        shapes.push_back(
            {currentShape, currentColor, startX, startY, endX, endY});
        glutPostRedisplay();
      }
    }
  }
}

// Mouse motion handler
void mouseMotion(int x, int y) {
  if (isDragging) {
    endX = x;
    endY = y;
    glutPostRedisplay(); // Trigger redraw for drag effect
  }
}

// Window resize handler (maintains viewport)
void reshape(int w, int h) {
  winWidth = w;
  winHeight = h;
  glViewport(0, 0, w, h);
}

int main(int argc, char **argv) {
  glutInit(&argc, argv);
  glutInitDisplayMode(GLUT_SINGLE | GLUT_RGB);
  glutInitWindowPosition(100, 100);
  glutInitWindowSize(500, 500);
  glutCreateWindow("Lab1: Interactive XP Computer - Chuxiao Han");

  glClearColor(1.0f, 1.0f, 1.0f, 1.0f); // White background

  glutDisplayFunc(display);
  glutMouseFunc(mouseClick);
  glutMotionFunc(mouseMotion);
  glutReshapeFunc(reshape);

  createMenu(); // Initialize menu

  glutMainLoop();
  return 0;
}
