#include "glwidget.h"
#include <QDebug>

#include <QFile>
#include <QTextStream>
#include <QStringList>
#include <limits>
#include <QRegularExpression>
#include <QFile>
#include <QTextStream>
#include <QStringList>
#include <limits>

MyGLWidget::MyGLWidget(QWidget *parent) : QOpenGLWidget(parent), m_vbo(QOpenGLBuffer::VertexBuffer) {

    luzEncendida = true;
    shaderEncendido = false;
    indexCamaraActual = 0;
    setFocusPolicy(Qt::StrongFocus);

    // Configuración de las 3 cámaras.
    // Cámara 0: Frontal hacia el interior de la caja.
    camPos[0]   = QVector3D(0.0f, 0.0f, 3.8f);
    camFrente[0] = QVector3D(0.0f, 0.0f, -1.0f).normalized();

    // Cámara 1: Superior derecha.
    camPos[1]   = QVector3D(1.8f, 1.5f, 3.0f);
    camFrente[1] = QVector3D(-0.5f, -0.4f, -1.0f).normalized();

    // Cámara 2: Inferior Izquierda.
    camPos[2]   = QVector3D(-1.0f, -1.0f, 2.0f);
    camFrente[2] = QVector3D(0.8f, 0.3f, -1.0f).normalized();

    // Calcular arriba y derecha para todas las cámaras y hacer cálculos de rayos correctamente.
    QVector3D worldUp(0.0f, 1.0f, 0.0f);
    for(int i=0; i<3; ++i) {
        camDerecha[i] = QVector3D::crossProduct(camFrente[i], worldUp).normalized();
        camArriba[i] = QVector3D::crossProduct(camDerecha[i], camFrente[i]).normalized();
    }
}

MyGLWidget::~MyGLWidget() {
    makeCurrent();
    m_vao.destroy();
    m_vbo.destroy();
    glDeleteBuffers(1, &m_ssbo);
    doneCurrent();
}

void MyGLWidget::initializeGL() {

    initializeOpenGLFunctions();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    // Compilar los Shaders. Comprobamos que todos los archivos se lean correctamente primero.

    if (!m_program.addShaderFromSourceFile(QOpenGLShader::Vertex, "raytracer.vert") ||
        !m_program.addShaderFromSourceFile(QOpenGLShader::Fragment, "raytracer.frag") ||
        !m_program.link()) {
        qDebug() << "Error en shaders:" << m_program.log();
        return;
    }

    // Se llama a la función para cargar el modelo obj y se calcula una Boundin Box AABB.
    std::vector<Triangulo> triangulos = cargarModeloObj("atena.obj");
    numTriangulos = triangulos.size();

    // Crear SSBO usando OpenGL.
    glGenBuffers(1, &m_ssbo);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_ssbo);
    glBufferData(GL_SHADER_STORAGE_BUFFER, triangulos.size() * sizeof(Triangulo), triangulos.data(), GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, m_ssbo);

    // Crear Caja contenedora de pantalla completa.
    crearBoxCompleta();
}

    // Función para crear la caja tipo Cornell Box en toda la pantalla.
void MyGLWidget::crearBoxCompleta() {

    float vertices[] = {
        -1.0f, -1.0f,   1.0f, -1.0f,  -1.0f,  1.0f,
        1.0f, -1.0f,   1.0f,  1.0f,  -1.0f,  1.0f
    };

    m_vao.create();
    m_vao.bind();
    m_vbo.create();
    m_vbo.bind();
    m_vbo.allocate(vertices, sizeof(vertices));
    m_program.bind();
    m_program.enableAttributeArray(0);
    m_program.setAttributeBuffer(0, GL_FLOAT, 0, 2);
    m_program.release();
    m_vao.release();
}

void MyGLWidget::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
    aspectRatio = float(w) / float(h ? h : 1);
}

void MyGLWidget::paintGL() {

    // --- debug ---
    qDebug() << "Ejecutando paintGL";

    glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // -------------
    //glClear(GL_COLOR_BUFFER_BIT);

    m_program.bind();

    // Enviar estados de luz y shaders al fragment.
    m_program.setUniformValue("luzEncendida", luzEncendida);
    m_program.setUniformValue("shaderEncendido", shaderEncendido);

    // Enviar vectores de cámara para construir los rayos.
    m_program.setUniformValue("camPos", camPos[indexCamaraActual]);
    m_program.setUniformValue("camFrente", camFrente[indexCamaraActual]);
    m_program.setUniformValue("camArriba", camArriba[indexCamaraActual]);
    m_program.setUniformValue("camDerecha", camDerecha[indexCamaraActual]);
    m_program.setUniformValue("aspectRatio", aspectRatio);

    // Enviar datos del obj.
    m_program.setUniformValue("aabbMin", aabbMin);
    m_program.setUniformValue("aabbMax", aabbMax);
    m_program.setUniformValue("numTriangulos", numTriangulos);

    m_vao.bind();
    glDrawArrays(GL_TRIANGLES, 0, 6);
    m_vao.release();
    m_program.release();
}



// Manejo de eventos.

void MyGLWidget::setLuzInterior() { luzEncendida = !luzEncendida; update(); }
void MyGLWidget::setShaders() { shaderEncendido = !shaderEncendido; update(); }
void MyGLWidget::setCamara(int index) { if(index >= 0 && index < 3) { indexCamaraActual = index; update(); } }

void MyGLWidget::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_1) setCamara(0);
    if (event->key() == Qt::Key_2) setCamara(1);
    if (event->key() == Qt::Key_3) setCamara(2);
    if (event->key() == Qt::Key_L) setLuzInterior();
    if (event->key() == Qt::Key_S) setShaders();
    QOpenGLWidget::keyPressEvent(event);
}

// Función para cargar el modelo obj.

std::vector<Triangulo> MyGLWidget::cargarModeloObj(const QString& ruta) {
    std::vector<Triangulo> resultTriangulos;

    // Inicializar el Bounding Box AABB con valores extremos.
    // Min se inicializa al máximo posible, y Max al mínimo posible.
    float inf = std::numeric_limits<float>::max();
    aabbMin = QVector3D(inf, inf, inf);
    aabbMax = QVector3D(-inf, -inf, -inf);

    // Listas temporales para guardar los datos del OBJ
    std::vector<QVector3D> temp_vertices;
    std::vector<QVector3D> temp_normales;

    QFile file(ruta);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qDebug() << "No se pudo abrir el archivo:" << ruta;
        return resultTriangulos;
    }

    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith("#")) continue;

        QStringList partes = line.split(QRegularExpression("\\s+"));

        if (partes[0] == "v" && partes.size() >= 4) {
            float x = partes[1].toFloat();
            float y = partes[2].toFloat();
            float z = partes[3].toFloat();

            temp_vertices.push_back(QVector3D(x, y, z));

            // Cálculo de AABB: Comparamos cada vértice nuevo para ver si expande caja.
            if (x < aabbMin.x()) aabbMin.setX(x);
            if (y < aabbMin.y()) aabbMin.setY(y);
            if (z < aabbMin.z()) aabbMin.setZ(z);

            if (x > aabbMax.x()) aabbMax.setX(x);
            if (y > aabbMax.y()) aabbMax.setY(y);
            if (z > aabbMax.z()) aabbMax.setZ(z);
        }


        else if (partes[0] == "vn" && partes.size() >= 4) {
            temp_normales.push_back(QVector3D(partes[1].toFloat(), partes[2].toFloat(), partes[3].toFloat()));
        }

        else if (partes[0] == "f" && partes.size() >= 4) {

            int vIndex[3], nIndex[3];

            for (int i = 0; i < 3; ++i) {
                QStringList indices = partes[i+1].split("/");
                vIndex[i] = indices[0].toInt() - 1;


                if (indices.size() >= 3 && !indices[2].isEmpty()) {
                    nIndex[i] = indices[2].toInt() - 1;
                } else {
                    nIndex[i] = -1;
                }
            }


            Triangulo tri;

            // Los vértices vec3 del obj se pasan a QVector4D.Se establece su útlimo valor en 0
            // para hacer padding y que el shader lo lea bien.
            tri.v0 = QVector4D(temp_vertices[vIndex[0]], 0.0f);
            tri.v1 = QVector4D(temp_vertices[vIndex[1]], 0.0f);
            tri.v2 = QVector4D(temp_vertices[vIndex[2]], 0.0f);

            // Si el archivo tiene una normal, se usa, si no se calcula una.
            if (nIndex[0] != -1) {
                tri.normal = QVector4D(temp_normales[nIndex[0]], 0.0f);
            } else {
                QVector3D borde1 = temp_vertices[vIndex[1]] - temp_vertices[vIndex[0]];
                QVector3D borde2 = temp_vertices[vIndex[2]] - temp_vertices[vIndex[0]];
                QVector3D flatNormal = QVector3D::crossProduct(borde1, borde2).normalized();
                tri.normal = QVector4D(flatNormal, 0.0f);
            }

            resultTriangulos.push_back(tri);
        }
    }

    // Normalización del modelo para ajustarlo en la caja.

    QVector3D centrar = (aabbMin + aabbMax) / 2.0f;
    QVector3D tamaño = aabbMax - aabbMin;
    float maxDim = std::max({tamaño.x(), tamaño.y(), tamaño.z()});
    if(maxDim == 0.0f) maxDim = 1.0f;
    float escala = 1.8f / maxDim; // Se hace que mida 1.8 unidades.

    // Ajustes de la posición del modelo.
    QVector3D targetPosition(1.0f, -1.1f, 0.5f);

    // Reiniciamos el AABB para recalcularlo con las nuevas posiciones.
    aabbMin = QVector3D(1e9, 1e9, 1e9);
    aabbMax = QVector3D(-1e9, -1e9, -1e9);


    // Reajuste del boundin box para el modelo reescalado.
    for (Triangulo& tri : resultTriangulos) {

        QVector3D v0 = (tri.v0.toVector3D() - centrar) * escala + targetPosition;
        QVector3D v1 = (tri.v1.toVector3D() - centrar) * escala + targetPosition;
        QVector3D v2 = (tri.v2.toVector3D() - centrar) * escala + targetPosition;

        tri.v0 = QVector4D(v0, 0.0f);
        tri.v1 = QVector4D(v1, 0.0f);
        tri.v2 = QVector4D(v2, 0.0f);


        for (const QVector3D& v : {v0, v1, v2}) {
            if (v.x() < aabbMin.x()) aabbMin.setX(v.x());
            if (v.y() < aabbMin.y()) aabbMin.setY(v.y());
            if (v.z() < aabbMin.z()) aabbMin.setZ(v.z());

            if (v.x() > aabbMax.x()) aabbMax.setX(v.x());
            if (v.y() > aabbMax.y()) aabbMax.setY(v.y());
            if (v.z() > aabbMax.z()) aabbMax.setZ(v.z());
        }
    }

    return resultTriangulos;
}
