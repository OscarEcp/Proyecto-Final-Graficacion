#ifndef GLWIDGET_H
#define GLWIDGET_H

#include <QOpenGLWidget>
#include <QOpenGLFunctions_4_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QKeyEvent>
#include <QVector3D>
#include <QVector4D>
#include <vector>

// Estructura de 16 bytes manejar los triángulos.
struct Triangulo {
    QVector4D v0;     // x, y, z, 0.0
    QVector4D v1;
    QVector4D v2;
    QVector4D normal;
};

class MyGLWidget : public QOpenGLWidget, protected QOpenGLFunctions_4_3_Core {
    Q_OBJECT

public:
    explicit MyGLWidget(QWidget *parent = nullptr);
    ~MyGLWidget();

public slots:
    void setLuzInterior();
    void setShaders();
    void setCamara(int index);

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void crearBoxCompleta();
    // Función para leer y cargar el modelo obj.
    std::vector<Triangulo> cargarModeloObj(const QString& ruta);

    QOpenGLShaderProgram m_program;
    QOpenGLVertexArrayObject m_vao;
    QOpenGLBuffer m_vbo;
    GLuint m_ssbo;

    // Variables para manejar las opciones de la escena.
    bool luzEncendida;
    bool shaderEncendido;

    // Variables para la cámara.
    int indexCamaraActual;
    QVector3D camPos[3];
    QVector3D camFrente[3];
    QVector3D camArriba[3];
    QVector3D camDerecha[3];

    // Datos del modelo cargado.
    int numTriangulos;
    QVector3D aabbMin;
    QVector3D aabbMax;
    float aspectRatio;
};

#endif // GLWIDGET_H
