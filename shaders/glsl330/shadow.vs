#version 330

in vec3 vertexPosition;

uniform mat4 mvp;
uniform mat4 matModel;

void main()
{
    gl_Position = mvp * matModel * vec4(vertexPosition, 1.0);
}