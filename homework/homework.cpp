#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <vector>
#include <random>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include <gl/glew.h>
#include <gl/freeglut.h>
#include <gl/freeglut_ext.h>
#include <gl/glm/glm.hpp>
#include <gl/glm/ext.hpp>
#include <gl/glm/gtc/matrix_transform.hpp>

void make_vertexShaders();
void make_fragmentShaders();
void make_shaderProgram();
GLvoid drawScene();
GLvoid Reshape(int w, int h);
GLvoid Keyboard(unsigned char key, int x, int y);
GLvoid SpecialKeys(int key, int x, int y);
GLvoid Timer(int value);

GLint width, height;
GLuint shaderProgramID;
GLuint vertexShader;
GLuint fragmentShader;

std::random_device rd;
std::mt19937 gen(rd());

// 미로 크기 변수 추가
int mazeWidth = 10;
int mazeHeight = 10;
bool mazeCreated = false;

// 애니메이션 제어 변수
bool mazeAnimation = false;
float animationTime = 0.0f;
const float ANIMATION_DURATION = 3.0f; // 3초 동안 애니메이션

float getRandomcolor()
{
	std::uniform_real_distribution<float> dis(0.2f, 0.8f);
	return dis(gen);
}

float getRandomHeight()
{
	std::uniform_real_distribution<float> dis(3.0f, 5.0f);
	return dis(gen);
}

class Shape {
public:
	std::vector<float> vertices;
	std::vector<float> colors;
	std::vector<int> index;
	float center[3]{};
	float size[3]{};
	float color[3]{};
	GLuint VAO, VBO[2], EBO;
	int x_rotate = 0, y_rotate = 0, revolution = 0;
	float translation[3] = { 0.0f };
	float x_rotationAngle = { 0.0f };
	float y_rotationAngle = { 0.0f };
	float revolutionAngle = { 0.0f };

	// 애니메이션을 위한 추가 변수들
	float animOffset[3] = { 0.0f }; // 애니메이션 오프셋
	bool isVisible = false; // 미로 큐브 가시성 제어

	// 미로 애니메이션을 위한 변수들
	float targetHeight = 0.0f;     // 목표 높이
	float currentHeight = 0.1f;    // 현재 높이 (최소값에서 시작)
	float animationDelay = 0.0f;   // 애니메이션 시작 지연 시간
	bool animationStarted = false; // 애니메이션 시작 여부
	int gridX = 0, gridY = 0;      // 격자 위치 (애니메이션 순서 계산용)
};

// 카메라 클래스 정의
class Camera {
public:
	glm::vec3 eye;    // 카메라 위치
	glm::vec3 at;     // 카메라가 바라보는 지점
	glm::vec3 up;     // 업 벡터

	// 애니메이션 제어 변수
	int x_rotate = 0, y_rotate = 0, revolution = 0;
	float revolutionAngle = 0.0f;
	float y_rotationAngle = 0.0f;
	float x_rotationAngle = 0.0f;

	// 공전 반지름과 초기 설정
	float revolutionRadius = 3.0f;
	glm::vec3 initialEye;  // 공전 시작 시의 위치 저장
	bool isRevolving = false;  // 공전 상태 추가

	Camera() {
		reset();
	}

	void reset() {
		eye = glm::vec3(0.0f, 5.0f, 10.0f);
		at = glm::vec3(0.0f, 0.0f, 0.0f);
		up = glm::vec3(0.0f, 1.0f, 0.0f);

		x_rotate = 0;
		y_rotate = 0;
		revolution = 0;
		revolutionAngle = 0.0f;
		y_rotationAngle = 0.0f;
		x_rotationAngle = 0.0f;
		isRevolving = false;

		// 초기 위치에서 공전 반지름 계산
		glm::vec3 toEye = eye - at;
		revolutionRadius = glm::length(toEye);
		initialEye = eye;
	}

	// View 행렬 생성
	glm::mat4 getViewMatrix() {
		glm::vec3 currentEye = eye;
		glm::vec3 currentAt = at;
		glm::vec3 currentUp = up;

		// 공전 (원점을 중심으로 카메라가 회전)
		if (revolutionAngle != 0.0f) {
			// 공전 시작 시점에서 초기 각도 계산
			if (!isRevolving) {
				isRevolving = true;
				glm::vec3 toEye = eye - at;
				revolutionRadius = glm::length(toEye);
				initialEye = eye;
			}

			// 원점을 중심으로 공전하되, Y 좌표는 초기값 유지
			float rad = glm::radians(revolutionAngle);

			// 초기 위치에서의 각도 계산
			glm::vec3 initialDirection = glm::normalize(initialEye - at);
			float initialAngle = atan2(initialDirection.z, initialDirection.x);

			// 현재 각도 = 초기 각도 + 회전량
			float currentAngle = initialAngle + rad;

			currentEye.x = at.x + cos(currentAngle) * revolutionRadius;
			currentEye.z = at.z + sin(currentAngle) * revolutionRadius;
			currentEye.y = initialEye.y;  // Y 좌표는 초기값 유지
		}
		else {
			isRevolving = false;
		}

		// Y축 자전 (카메라가 제자리에서 좌우 회전)
		if (y_rotationAngle != 0.0f) {
			glm::mat4 rotY = glm::rotate(glm::mat4(1.0f), glm::radians(y_rotationAngle), glm::vec3(0, 1, 0));
			glm::vec4 newAt = rotY * glm::vec4(currentAt - currentEye, 1.0f);
			currentAt = currentEye + glm::vec3(newAt);
		}

		return glm::lookAt(currentEye, currentAt, currentUp);
	}

	// 카메라 이동
	void moveX(float delta) {
		glm::vec3 right = glm::normalize(glm::cross(at - eye, up));
		eye += right * delta;
		at += right * delta;

		// 이동 후에는 공전 상태 리셋
		isRevolving = false;
		initialEye = eye;
		glm::vec3 toEye = eye - at;
		revolutionRadius = glm::length(toEye);
	}

	void moveZ(float delta) {
		glm::vec3 forward = glm::normalize(at - eye);
		eye += forward * delta;
		at += forward * delta;

		// 이동 후에는 공전 상태 리셋
		isRevolving = false;
		initialEye = eye;
		glm::vec3 toEye = eye - at;
		revolutionRadius = glm::length(toEye);
	}
};

Shape maze[25][25];
Shape ground; // 바닥 추가
std::vector<Shape*> shapes; // 동적으로 관리할 수 있게 변경

GLvoid initBuffer(Shape& shape);

Camera camera;
bool cameraAnimation = false;

// 바닥 경계 설정
const float GROUND_SIZE = 5.0f;

// 콘솔 입력 함수 추가
void getMazeInput() {
	std::cout << "미로의 가로 나누기 개수를 입력하세요 (5-25): ";
	std::cin >> mazeWidth;

	while (mazeWidth < 5 || mazeWidth > 25) {
		std::cout << "잘못된 입력입니다. 5에서 25 사이의 값을 입력하세요: ";
		std::cin >> mazeWidth;
	}

	std::cout << "미로의 세로 나누기 개수를 입력하세요 (5-25): ";
	std::cin >> mazeHeight;

	while (mazeHeight < 5 || mazeHeight > 25) {
		std::cout << "잘못된 입력입니다. 5에서 25 사이의 값을 입력하세요: ";
		std::cin >> mazeHeight;
	}

	std::cout << "미로 크기가 설정되었습니다: " << mazeWidth << " x " << mazeHeight << std::endl;
}

void createCube(Shape& s);

// 미로 생성 함수 추가
void createMaze() {
	// 기존 shapes 벡터 초기화
	shapes.clear();

	// 바닥 추가
	shapes.push_back(&ground);

	// 미로 큐브들의 크기 계산
	float cubeSize = GROUND_SIZE / std::max(mazeWidth, mazeHeight);
	float halfSize = cubeSize * 0.4f; // 큐브 크기를 조금 작게 해서 간격 생성

	// 미로 시작 위치 계산 (중앙 정렬)
	float startX = -(mazeWidth * cubeSize) / 2.0f + cubeSize / 2.0f;
	float startZ = -(mazeHeight * cubeSize) / 2.0f + cubeSize / 2.0f;

	// 애니메이션 초기화
	mazeAnimation = true;
	animationTime = 0.0f;

	for (int i = 0; i < mazeHeight; i++) {
		for (int j = 0; j < mazeWidth; j++) {
			// 미로 큐브 위치 설정
			maze[i][j].center[0] = startX + j * cubeSize;
			maze[i][j].center[1] = 0.0f; // 바닥 위에 놓기
			maze[i][j].center[2] = startZ + i * cubeSize;

			// 큐브 크기 설정
			maze[i][j].size[0] = halfSize;
			maze[i][j].size[2] = halfSize;

			// 목표 높이 설정 (3.0f~5.0f 범위)
			maze[i][j].targetHeight = getRandomHeight() / 2.0f;

			// 애니메이션 초기값 설정
			maze[i][j].currentHeight = 0.1f; // 최소 높이에서 시작
			maze[i][j].size[1] = maze[i][j].currentHeight;
			maze[i][j].center[1] = maze[i][j].currentHeight;

			// 격자 위치 저장
			maze[i][j].gridX = j;
			maze[i][j].gridY = i;

			// 위치에 따른 애니메이션 지연 계산 (중앙에서부터 퍼져나가는 효과)
			float distanceFromCenter = sqrt(pow(j - mazeWidth / 2.0f, 2) + pow(i - mazeHeight / 2.0f, 2));
			maze[i][j].animationDelay = distanceFromCenter * 0.1f;
			maze[i][j].animationStarted = false;

			// 랜덤 색상 설정
			maze[i][j].color[0] = getRandomcolor();
			maze[i][j].color[1] = getRandomcolor();
			maze[i][j].color[2] = getRandomcolor();

			// 큐브 생성
			createCube(maze[i][j]);
			maze[i][j].isVisible = true;

			// shapes 벡터에 추가
			shapes.push_back(&maze[i][j]);
		}
	}

	mazeCreated = true;
	std::cout << "미로 생성이 시작되었습니다! (애니메이션 진행중)" << std::endl;
}

// 미로 애니메이션 업데이트 함수
void updateMazeAnimation(float deltaTime) {
	if (!mazeAnimation) return;

	animationTime += deltaTime;
	bool animationComplete = true;

	for (int i = 0; i < mazeHeight; i++) {
		for (int j = 0; j < mazeWidth; j++) {
			Shape& cube = maze[i][j];

			// 지연 시간이 지났는지 확인
			if (animationTime >= cube.animationDelay) {
				if (!cube.animationStarted) {
					cube.animationStarted = true;
				}

				// 애니메이션 진행도 계산
				float localTime = animationTime - cube.animationDelay;
				float progress = localTime / ANIMATION_DURATION;

				if (progress < 1.0f) {
					// 이징 함수 적용 (부드러운 애니메이션)
					float easedProgress = 1.0f - pow(1.0f - progress, 3.0f); // cubic ease-out

					// 현재 높이 계산
					cube.currentHeight = 0.1f + (cube.targetHeight - 0.1f) * easedProgress;
					cube.size[1] = cube.currentHeight;
					cube.center[1] = cube.currentHeight;

					// 큐브 재생성
					createCube(cube);

					animationComplete = false;
				}
				else {
					// 애니메이션 완료
					cube.currentHeight = cube.targetHeight;
					cube.size[1] = cube.currentHeight;
					cube.center[1] = cube.currentHeight;
					createCube(cube);
				}
			}
			else {
				animationComplete = false;
			}
		}
	}

	if (animationComplete) {
		mazeAnimation = false;
		std::cout << "미로 생성 애니메이션이 완료되었습니다!" << std::endl;
	}
}

void createCube(Shape& s)
{
	float x1 = s.center[0] - s.size[0];
	float x2 = s.center[0] + s.size[0];
	float y1 = s.center[1] - s.size[1];
	float y2 = s.center[1] + s.size[1];
	float z1 = s.center[2] - s.size[2];
	float z2 = s.center[2] + s.size[2];

	s.vertices = {
		// 앞면 (z2) - 정면을 향하는 면
		x1, y1, z2,   // 0: 왼쪽 아래
		x2, y1, z2,   // 1: 오른쪽 아래
		x2, y2, z2,   // 2: 오른쪽 위
		x1, y2, z2,   // 3: 왼쪽 위

		// 뒷면 (z1) - 뒤쪽을 향하는 면
		x2, y1, z1,   // 4: 오른쪽 아래
		x1, y1, z1,   // 5: 왼쪽 아래
		x1, y2, z1,   // 6: 왼쪽 위
		x2, y2, z1,   // 7: 오른쪽 위

		// 오른쪽면 (x2)
		x2, y1, z2,   // 8: 앞 아래
		x2, y1, z1,   // 9: 뒤 아래
		x2, y2, z1,   // 10: 뒤 위
		x2, y2, z2,   // 11: 앞 위

		// 왼쪽면 (x1)
		x1, y1, z1,   // 12: 뒤 아래
		x1, y1, z2,   // 13: 앞 아래
		x1, y2, z2,   // 14: 앞 위
		x1, y2, z1,   // 15: 뒤 위

		// 윗면 (y2)
		x1, y2, z2,   // 16: 앞 왼쪽
		x2, y2, z2,   // 17: 앞 오른쪽
		x2, y2, z1,   // 18: 뒤 오른쪽
		x1, y2, z1,   // 19: 뒤 왼쪽

		// 아랫면 (y1)
		x1, y1, z1,   // 20: 뒤 왼쪽
		x2, y1, z1,   // 21: 뒤 오른쪽
		x2, y1, z2,   // 22: 앞 오른쪽
		x1, y1, z2    // 23: 앞 왼쪽
	};

	s.colors = {
		// 앞면
		s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],
		// 뒷면
		s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],
		// 오른쪽면
		s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],
		// 왼쪽면
		s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],
		// 윗면
		s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],
		// 아랫면
		s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2],  s.color[0], s.color[1], s.color[2]
	};

	// 올바른 와인딩 순서로 인덱스 정의 (반시계 방향)
	s.index = {
		// 앞면 (z2)
		0, 1, 2,  2, 3, 0,

		// 뒷면 (z1)
		4, 5, 6,  6, 7, 4,

		// 오른쪽면 (x2)
		8, 9, 10,  10, 11, 8,

		// 왼쪽면 (x1)
		12, 13, 14,  14, 15, 12,

		// 윗면 (y2)
		16, 17, 18,  18, 19, 16,

		// 아랫면 (y1)
		20, 21, 22,  22, 23, 20
	};

	initBuffer(s);
}

// 바닥 생성 함수 추가
void createGround(Shape& shape) {
	shape.center[0] = 0.0f;
	shape.center[1] = 0.0f;
	shape.center[2] = 0.0f;
	shape.size[0] = GROUND_SIZE;
	shape.size[1] = 0.1f;
	shape.size[2] = GROUND_SIZE;
	shape.color[0] = 1.0f;
	shape.color[1] = 1.0f;
	shape.color[2] = 1.0f;
	shape.isVisible = true;

	createCube(shape);
}

void reset() {
	// 미로 초기화
	shapes.clear();
	mazeCreated = false;
	mazeAnimation = false;
	animationTime = 0.0f;

	// 바닥만 다시 추가
	createGround(ground);
	shapes.push_back(&ground);

	std::cout << "미로가 초기화되었습니다. 'r' 키를 눌러 새 미로를 생성하세요." << std::endl;
}

void rotate_Matrix(glm::mat4& matrix, glm::vec3 pre_trans, float angle, glm::vec3 rotate)
{
	matrix = glm::translate(matrix, pre_trans);
	matrix = glm::rotate(matrix, glm::radians(angle), rotate);
	matrix = glm::translate(matrix, -pre_trans);
}

void scale_Matrix(glm::mat4& matrix, glm::vec3 pre_trans, glm::vec3 scale)
{
	matrix = glm::translate(matrix, pre_trans);
	matrix = glm::scale(matrix, scale);
	matrix = glm::translate(matrix, -pre_trans);
}

void addint(int& value) {
	if (value == 0)
		value = 1;
	else
		value = 0;
}
void subint(int& value) {
	if (value == 0)
		value = -1;
	else
		value = 0;
}

void main(int argc, char** argv)
{
	width = 500;
	height = 500;
	glutInit(&argc, argv);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
	glutInitWindowPosition(100, 100);
	glutInitWindowSize(width, height);
	glutCreateWindow("Tank Animation");
	glewExperimental = GL_TRUE;
	glewInit();

	// 깊이 테스트 활성화
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LESS);

	// 면 제거 활성화 (겹침 문제 해결)
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);

	// 셰이더 프로그램 먼저 생성
	make_shaderProgram();

	// 미로 크기 입력 받기
	getMazeInput();

	createGround(ground); // 바닥 생성
	shapes.push_back(&ground);

	std::cout << "=== 조작법 ===" << std::endl;
	std::cout << "o/p: 투영을 선택한다 (직각 투영 / 원근 투영)" << std::endl;
	std::cout << "z/Z: 원근 투영 시 z축으로 이동할 수있게한다." << std::endl;
	std::cout << "m/M: 육면체들이 위 아래로움직인다/멈춘다." << std::endl;
	std::cout << "y/Y: 카메라가 바닥의 y축을 기준으로 양/음방향으로회전한다." << std::endl;
	std::cout << "r: 미로를 제작한다. " << std::endl;
	std::cout << "v: 육면체들 움직임이 멈추고낮은높이로변한다." << std::endl;
	std::cout << "s: 미로에서 객체가 나타난다." << std::endl;
	std::cout << "→/←/↑/↓: 객체를 미로에서 앞/뒤/좌/우 이동. 미니맵에서 객체이동확인할수있어야함." << std::endl;
	std::cout << "+/-: 육면체 이동하는 속도 증가/감소" << std::endl;
	std::cout << "1/3: 카메라 시점 1인칭/3인칭 변환" << std::endl;
	std::cout << "c: 모든 값 초기화" << std::endl;
	std::cout << "q: 프로그램 종료하기" << std::endl;

	camera.reset();

	glutDisplayFunc(drawScene);
	glutReshapeFunc(Reshape);
	glutKeyboardFunc(Keyboard);
	glutSpecialFunc(SpecialKeys);
	glutTimerFunc(16, Timer, 0);
	glutMainLoop();
}

char* filetobuf(const char* file)
{
	FILE* fptr;
	long length;
	char* buf;
	fptr = fopen(file, "rb");
	if (!fptr)
		return NULL;
	fseek(fptr, 0, SEEK_END);
	length = ftell(fptr);
	buf = (char*)malloc(length + 1);
	fseek(fptr, 0, SEEK_SET);
	fread(buf, length, 1, fptr);
	fclose(fptr);
	buf[length] = 0;
	return buf;
}

void make_vertexShaders()
{
	GLchar* vertexSource;
	vertexSource = filetobuf("vertex_3d.glsl");
	vertexShader = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vertexShader, 1, &vertexSource, NULL);
	glCompileShader(vertexShader);
	GLint result;
	GLchar errorLog[512];
	glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &result);
	if (!result)
	{
		glGetShaderInfoLog(vertexShader, 512, NULL, errorLog);
		std::cerr << "ERROR: vertex shader 컴파일 실패\n" << errorLog << std::endl;
		return;
	}
}

void make_fragmentShaders()
{
	GLchar* fragmentSource;
	fragmentSource = filetobuf("fragment_3d.glsl");
	fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fragmentShader, 1, &fragmentSource, NULL);
	glCompileShader(fragmentShader);
	GLint result;
	GLchar errorLog[512];
	glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &result);
	if (!result)
	{
		glGetShaderInfoLog(fragmentShader, 512, NULL, errorLog);
		std::cerr << "ERROR: frag_shader 컴파일 실패\n" << errorLog << std::endl;
		return;
	}
}

void make_shaderProgram()
{
	make_vertexShaders();
	make_fragmentShaders();

	shaderProgramID = glCreateProgram();

	glAttachShader(shaderProgramID, vertexShader);
	glAttachShader(shaderProgramID, fragmentShader);
	glLinkProgram(shaderProgramID);

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	glUseProgram(shaderProgramID);
}

GLvoid initBuffer(Shape& shape)
{
	glGenVertexArrays(1, &shape.VAO);
	glBindVertexArray(shape.VAO);
	glGenBuffers(2, shape.VBO);
	glGenBuffers(1, &shape.EBO);

	glBindBuffer(GL_ARRAY_BUFFER, shape.VBO[0]);
	glBufferData(GL_ARRAY_BUFFER, shape.vertices.size() * sizeof(float), shape.vertices.data(), GL_STATIC_DRAW);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, 0);
	glEnableVertexAttribArray(0);

	glBindBuffer(GL_ARRAY_BUFFER, shape.VBO[1]);
	glBufferData(GL_ARRAY_BUFFER, shape.colors.size() * sizeof(float), shape.colors.data(), GL_STATIC_DRAW);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, 0);
	glEnableVertexAttribArray(1);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.EBO);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, shape.index.size() * sizeof(unsigned int), shape.index.data(), GL_STATIC_DRAW);
}

GLvoid drawScene()
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glUseProgram(shaderProgramID);

	glm::mat4 view = camera.getViewMatrix();
	glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)width / (float)height, 0.1f, 100.0f);

	glm::mat4 baseRotation = glm::mat4(1.0f);

	unsigned int modelLocation = glGetUniformLocation(shaderProgramID, "Matrix");

	for (auto& shape : shapes) {
		if (!shape->isVisible) continue; // 가시성 체크

		glm::mat4 modelMatrix = baseRotation;

		// 기본 이동 변환 (애니메이션 오프셋 포함)
		modelMatrix = glm::translate(modelMatrix, glm::vec3(
			shape->translation[0] + shape->animOffset[0],
			shape->translation[1] + shape->animOffset[1],
			shape->translation[2] + shape->animOffset[2]
		));

		glm::mat4 finalMatrix = projection * view * modelMatrix;
		glUniformMatrix4fv(modelLocation, 1, GL_FALSE, glm::value_ptr(finalMatrix));
		glBindVertexArray(shape->VAO);
		glDrawElements(GL_TRIANGLES, shape->index.size(), GL_UNSIGNED_INT, 0);
	}

	glutSwapBuffers();
}

GLvoid Reshape(int w, int h)
{
	glViewport(0, 0, w, h);
	width = w;
	height = h;
}

// Keyboard 함수에 새로운 카메라 조작 키 추가
GLvoid Keyboard(unsigned char key, int x, int y)
{
	switch (key) {
	case 'o': // 직각 투영
		break;
	case 'p': // 원근 투영
		break;
	case 'z': // z축 음방향 이동
		break;
	case 'Z': // z축 양방향 이동
		break;
	case 'm': // 육면체들 움직임
		break;
	case 'M': // 육면체들 멈춤
		break;
	case 'y': // 카메라 바닥 y축 기준 음방향 회전
		break;
	case 'Y': // 카메라 바닥 y축 기준 양방향 회전
		break;
	case 'r': // 미로 제작
		createMaze();
		break;
	case 'v': // 육면체들 낮은 높이로 변함
		break;
	case 's': // 미로에서 객체 나타남
		break;
	case '+': // 육면체 이동 속도 증가
		break;
	case '-': // 육면체 이동 속도 감소
		break;
	case '1': // 카메라 시점 1인칭
		break;
	case '3': // 카메라 시점 3인칭
		break;
	case 'c': // 모든 값 초기화
		camera.reset();
		reset();
		break;
	case 'q': // 프로그램 종료
		glutLeaveMainLoop();
		break;
	}
	glutPostRedisplay();
}

GLvoid SpecialKeys(int key, int x, int y)
{
	switch (key) {
	case GLUT_KEY_UP: // 위쪽 방향키 - z축 양방향 이동

		break;
	case GLUT_KEY_DOWN: // 아래쪽 방향키 - z축 음방향 이동

		break;
	case GLUT_KEY_LEFT: // 왼쪽 방향키 - x축 양방향 이동

		break;
	case GLUT_KEY_RIGHT: // 오른쪽 방향키 - x축 음방향 이동

		break;
	}
	glutPostRedisplay();
}

// Timer 함수에 애니메이션 업데이트 추가
GLvoid Timer(int value)
{
	// 미로 애니메이션 업데이트 (16ms = 0.016초)
	updateMazeAnimation(0.016f);

	glutPostRedisplay();
	glutTimerFunc(16, Timer, 0);
}