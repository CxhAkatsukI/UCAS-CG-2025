// main.cpp - Static Computer Drawing
#include <GL/glut.h>
#include <math.h>

const float PI = 3.1415926535f;

// Helper: Draws a filled circle
// segments: Higher value = smoother circle
void drawCircle(float x, float y, float r, int segments) {
    glBegin(GL_POLYGON);
    for (int i = 0; i < segments; i++) {
        float theta = 2.0f * PI * float(i) / float(segments);
        float dx = r * cosf(theta);
        float dy = r * sinf(theta);
        glVertex2f(x + dx, y + dy);
    }
    glEnd();
}

// Helper: Sets standard Windows XP colors with intensity scaling
void setXPColor(int quadrant, float intensity) {
    // Intensity: 1.0 = base, >1.0 = highlight, <1.0 = shadow
    switch (quadrant) {
        case 0: glColor3f(0.95f * intensity, 0.31f * intensity, 0.13f * intensity); break; // Red (Top-Left)
        case 1: glColor3f(0.49f * intensity, 0.73f * intensity, 0.06f * intensity); break; // Green (Top-Right)
        case 2: glColor3f(0.00f * intensity, 0.66f * intensity, 0.91f * intensity); break; // Blue (Bot-Left)
        case 3: glColor3f(0.98f * intensity, 0.73f * intensity, 0.02f * intensity); break; // Yellow (Bot-Right)
    }
}

// Core: Draws a single wavy flag segment
// xStart, xEnd: Horizontal range
// yOffset: Base Y position
// quadrant: 0=Red, 1=Green, 2=Blue, 3=Yellow
void drawWavePart(float xStart, float xEnd, float yOffset, int quadrant) {
    int segments = 20; // Higher = smoother curve
    float dx = (xEnd - xStart) / segments;
    
    // Use quad strips for a smooth surface
    glBegin(GL_QUAD_STRIP);
    
    for (int i = 0; i <= segments; i++) {
        float x = xStart + i * dx;
        
        // --- Math logic: Sine wave simulates the flag ripple ---
        // Parameters tuned to match the specific XP wave shape
        // -sin() ensures the correct peak/valley orientation
        float waveHeight = -sin(x * 10.0f) * 0.05f; 
        
        // Calculate top and bottom Y coordinates (thickness)
        float yTop = yOffset + waveHeight + 0.07f;
        float yBot = yOffset + waveHeight - 0.06f; 

        // --- Gradient logic ---
        // Brighter top/darker bottom creates 3D depth
        setXPColor(quadrant, 1.1f); // Highlight
        glVertex2f(x, yTop);
        
        setXPColor(quadrant, 0.85f); // Shadow
        glVertex2f(x, yBot);
    }
    glEnd();
}

void drawXPLogo() {
    // Enable anti-aliasing for smoother edges
    glEnable(GL_LINE_SMOOTH);
    glEnable(GL_POLYGON_SMOOTH);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glPushMatrix();

    // 1. Translate: Position on screen
    glTranslatef(0.0f, 0.2f, 0.0f);

    // 2. Rotate: Slight tilt (shearing adds most of the angle)
    glRotatef(5.0f, 0.0f, 0.0f, 1.0f); 

    // 3. Shear: Manually apply a shear matrix since OpenGL lacks glShear
    // Shear X based on Y to slant the top rightward
    float k = 0.45f; // Shear intensity
    float shearMatrix[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        k,    1.0f, 0.0f, 0.0f, // k is the shear factor
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    // Note: OpenGL applies transforms in reverse (Shear -> Rotate -> Translate)
    glMultMatrixf(shearMatrix);

    // 4. Scale: Slightly compress width
    glScalef(0.85f, 1.0f, 1.0f);

    // --- Draw the four flag quadrants ---
    float gap = 0.015f; 

    // Red (Top-Left)
    drawWavePart(-0.20f, -gap, 0.12f, 0);
    // Green (Top-Right)
    drawWavePart(gap, 0.20f, 0.12f, 1);
    // Blue (Bot-Left)
    drawWavePart(-0.20f, -gap, -0.03f, 2);
    // Yellow (Bot-Right)
    drawWavePart(gap, 0.20f, -0.03f, 3);

    glPopMatrix();
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT); 

    // --- 1. Draw Monitor Bezel ---
    glColor3f(0.8f, 0.8f, 0.8f); 
    glRectf(-0.6f, 0.6f, 0.6f, -0.2f); 
    
    // Bezel outline
    glColor3f(0.0f, 0.0f, 0.0f); 
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
        glVertex2f(-0.6f, 0.6f);
        glVertex2f(0.6f, 0.6f);
        glVertex2f(0.6f, -0.2f);
        glVertex2f(-0.6f, -0.2f);
    glEnd();

    // --- 2. Draw Screen (Black background) ---
    glColor3f(0.0f, 0.0f, 0.0f); 
    glRectf(-0.5f, 0.5f, 0.5f, -0.1f);

    // --- 3. Draw Stand/Base ---
    glColor3f(0.3f, 0.3f, 0.3f);
    glRectf(-0.1f, -0.2f, 0.1f, -0.3f);
    glRectf(-0.25f, -0.3f, 0.25f, -0.4f);

    // --- 4. Draw Windows XP Logo ---
    drawXPLogo();

    // --- 5. Draw Loading Bar ---
    // Dark grey slot
    glColor3f(0.3f, 0.3f, 0.3f);
    glRectf(-0.2f, -0.05f, 0.2f, -0.08f);
    
    // Three blue progress blocks
    glColor3f(0.00f, 0.66f, 0.91f);
    glRectf(-0.15f, -0.055f, -0.10f, -0.075f);
    glRectf(-0.05f, -0.055f, 0.0f, -0.075f);
    glRectf(0.05f, -0.055f, 0.10f, -0.075f);

    glFlush(); 
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_SINGLE | GLUT_RGB);
    glutInitWindowPosition(100, 100);
    glutInitWindowSize(500, 500);
    glutCreateWindow("Lab1: Small (XP) Computer - Chuxiao Han"); // Remember to update ID

    glClearColor(1.0f, 1.0f, 1.0f, 1.0f); // White background
    
    glutDisplayFunc(display);
    glutMainLoop();
    return 0;
}
