#version 430 core
out vec4 FragColor;
in vec2 fragCoord;

uniform vec3 camPos;
uniform vec3 camFrente;
uniform vec3 camArriba;
uniform vec3 camDerecha;
uniform float aspectRatio;

uniform bool luzEncendida;
uniform bool shaderEncendido;

uniform vec3 aabbMin;
uniform vec3 aabbMax;
uniform int numTriangulos;

struct Triangulo { vec4 v0; vec4 v1; vec4 v2; vec4 normal; };
layout(std430, binding = 0) buffer TrianguloBuffer { Triangulo triangulos[]; };

struct Rayo { vec3 origin; vec3 direction; };
struct HitRecord { float t; vec3 point; vec3 normal; int matTipo; };

// Identificadores de shader de los materiales.
const int MAT_PARED  = 0;
const int MAT_METAL = 1;
const int MAT_CRISTAL = 2;


// Lógica para calcular las intersecciones analíticas de los elementos.

// Intersección con el plano.
bool intersectPlano(Rayo ray, vec3 normal, vec3 p0, float tMin, float tMax, inout HitRecord rec, int matTipo) {
    float denom = dot(normal, ray.direction);
    if (abs(denom) > 1e-6) {
        float t = dot(p0 - ray.origin, normal) / denom;
        if (t > tMin && t < tMax && t < rec.t) {
            rec.t = t; rec.point = ray.origin + t * ray.direction; rec.normal = normal; rec.matTipo = matTipo;
            return true;
        }
    }
    return false;
}

// Intersección para la esfera.
bool intersectEsfera(Rayo ray, vec3 centro, float radio, float tMin, float tMax, inout HitRecord rec, int matTipo) {
    vec3 oc = ray.origin - centro;
    float a = dot(ray.direction, ray.direction);
    float b = dot(oc, ray.direction);
    float c = dot(oc, oc) - radio * radio;
    float discriminante = b * b - a * c;

    if (discriminante > 0.0) {
        float sqrtD = sqrt(discriminante);
        float temp = (-b - sqrtD) / a;
        if (temp > tMin && temp < tMax && temp < rec.t) {
            rec.t = temp; rec.point = ray.origin + temp * ray.direction;
            rec.normal = normalize(rec.point - centro); rec.matTipo = matTipo;
            return true;
        }
        temp = (-b + sqrtD) / a;
        if (temp > tMin && temp < tMax && temp < rec.t) {
            rec.t = temp; rec.point = ray.origin + temp * ray.direction;
            rec.normal = normalize(rec.point - centro); rec.matTipo = matTipo;
            return true;
        }
    }
    return false;
}

// Intersección para la caja delimitadora.
bool intersectAABB(Rayo ray) {
    vec3 invDir = 1.0 / ray.direction;
    vec3 t0 = (aabbMin - ray.origin) * invDir;
    vec3 t1 = (aabbMax - ray.origin) * invDir;
    vec3 tmin = min(t0, t1); vec3 tmax = max(t0, t1);
    float tnear = max(max(tmin.x, tmin.y), tmin.z); float tfar = min(min(tmax.x, tmax.y), tmax.z);
    return tfar >= tnear && tfar > 0.0;
}

// Interseccion para los triángulos.
bool intersectTriangulo(Rayo ray, vec3 v0, vec3 v1, vec3 v2, vec3 normal, float tMin, float tMax, inout HitRecord rec, int matTipo) {
    vec3 borde1 = v1 - v0; vec3 borde2 = v2 - v0;
    vec3 h = cross(ray.direction, borde2); float a = dot(borde1, h);
    if (abs(a) < 1e-7) return false;
    float f = 1.0 / a; vec3 s = ray.origin - v0; float u = f * dot(s, h);
    if (u < 0.0 || u > 1.0) return false;
    vec3 q = cross(s, borde1); float v = f * dot(ray.direction, q);
    if (v < 0.0 || u + v > 1.0) return false;
    float t = f * dot(borde2, q);

    if (t > tMin && t < tMax && t < rec.t) {
        rec.t = t; rec.point = ray.origin + ray.direction * t;
        rec.normal = normalize(normal); rec.matTipo = matTipo;
        return true;
    }
    return false;
}


// Evaluación del mundo para las intersecciones.
bool mapeoMundo(Rayo ray, float tMin, float tMax, inout HitRecord rec) {

    bool hit = false;
    rec.t = tMax;

    // Planos de la caja Cornell Box.
    if(intersectPlano(ray, vec3(0,1,0), vec3(0,-2,0), tMin, tMax, rec, MAT_PARED)) hit = true; // Piso
    if(intersectPlano(ray, vec3(0,-1,0), vec3(0,2,0), tMin, tMax, rec, MAT_PARED)) hit = true; // Techo
    if(intersectPlano(ray, vec3(1,0,0), vec3(-2,0,0), tMin, tMax, rec, MAT_PARED)) hit = true; // Pared Izquierda
    if(intersectPlano(ray, vec3(-1,0,0), vec3(2,0,0), tMin, tMax, rec, MAT_PARED)) hit = true; // Pared Derecha
    if(intersectPlano(ray, vec3(0,0,1), vec3(0,0,-2), tMin, tMax, rec, MAT_PARED)) hit = true; // Pared Fondo

    // Esfera Analítica. Del lado izquierdo en la caja y con efecto metálico.
    if(intersectEsfera(ray, vec3(-0.8, -1.0, -0.5), 1.0, tMin, tMax, rec, MAT_METAL)) hit = true;

    // Modelo Obj del lado derecho con efecto de cristal transparente.
    if (numTriangulos > 0 && intersectAABB(ray)) {
        for (int i = 0; i < numTriangulos; i++) {
            if (intersectTriangulo(ray, triangulos[i].v0.xyz, triangulos[i].v1.xyz, triangulos[i].v2.xyz, triangulos[i].normal.xyz, tMin, tMax, rec, MAT_CRISTAL)) hit = true;
        }
    }
    return hit;
}


// Cálculo de iluminación directa.

vec3 getLuzDirecta(HitRecord rec, vec3 viewPos) {
    vec3 luzPos1 = vec3(0.0, 1.9, 0.0);
    vec3 luzPos2 = vec3(4.0, 1.0, 4.0);
    vec3 color = vec3(0.0);

    vec3 matColor = vec3(0.7);

    // Color de las paredes de la caja.
        if (rec.matTipo == MAT_PARED) {
            if (rec.normal.x > 0.5)       matColor = vec3(0.6, 0.1, 0.1); // Izquierda
            else if (rec.normal.x < -0.5) matColor = vec3(0.5, 0.1, 0.5); // Derecha
            else if (rec.normal.y > 0.5)  matColor = vec3(0.9, 0.9, 0.9); // Piso
            else if (rec.normal.y < -0.5) matColor = vec3(1.0, 1.0, 1.0); // Techo
            else if (rec.normal.z > 0.5)  matColor = vec3(0.20, 0.40, 0.20); // Fondo
            else                          matColor = vec3(0.85);
        }


    // Colores para los efectos de los materiales del shader.
    if (rec.matTipo == MAT_METAL) matColor = vec3(0.8, 0.85, 0.9);
    if (rec.matTipo == MAT_CRISTAL) matColor = vec3(0.9, 0.95, 0.95);

    // Luz 1 del techo.
    if (luzEncendida) {
        vec3 luzDir1 = normalize(luzPos1 - rec.point);
        Rayo rayoSombra;
        rayoSombra.origin = rec.point + rec.normal * 0.001;
        rayoSombra.direction = luzDir1;
        HitRecord shadowRec;

        // Ajuste para el cálculo de sombras.
        if (!mapeoMundo(rayoSombra, 0.001, length(luzPos1 - rec.point), shadowRec)) {
            float diff = max(dot(rec.normal, luzDir1), 0.0);
            color += diff * vec3(0.7, 0.7, 1.0) * matColor;

            // Ajuste del brillo especular.
            vec3 viewDir = normalize(viewPos - rec.point);
            vec3 refDir = reflect(-luzDir1, rec.normal);
            float spec = pow(max(dot(viewDir, refDir), 0.0), 32.0);
            color += vec3(0.4) * spec;
        }
    }

    // Luz 2 tenue externa.
    vec3 luzDir2 = normalize(luzPos2 - rec.point);
    float diff2 = max(dot(rec.normal, luzDir2), 0.0);
    color += diff2 * vec3(0.15) * matColor;

    // Ajuste ambiental.
    color += vec3(0.06) * matColor;
    return color;
}


void main() {

    vec3 rDerecha = camDerecha * fragCoord.x * aspectRatio;
    vec3 rArriba = camArriba * fragCoord.y;

    Rayo ray;
    ray.origin = camPos;
    ray.direction = normalize(camFrente + rDerecha + rArriba);

    HitRecord rec;
    vec3 colorFinal = vec3(0.0);

    if (mapeoMundo(ray, 0.001, 9999.0, rec)) {
        // Se obtener el color base e iluminación directa.
        colorFinal = getLuzDirecta(rec, camPos);

        // Procesar shaders si se activan.
        if (shaderEncendido) {

            // Metálico.
            if (rec.matTipo == MAT_METAL) {
                Rayo refRay;
                refRay.origin = rec.point + rec.normal * 0.002;
                refRay.direction = reflect(ray.direction, rec.normal);
                HitRecord refRec;

                vec3 refColor = vec3(0.05);
                if (mapeoMundo(refRay, 0.001, 9999.0, refRec)) {
                    refColor = getLuzDirecta(refRec, rec.point);
                }
                // Ajuste de porcentaje para obtener mayor o menor efecto tipo espejo reflejante.
                colorFinal = mix(colorFinal, refColor, 0.85);
            }
            // Cristal transparente.
            else if (rec.matTipo == MAT_CRISTAL) {
                Rayo refrRay;
                refrRay.direction = refract(ray.direction, rec.normal, 1.0 / 1.5);

                // Para lograr un efecto de raytracing movemos el rayo un poco para que salte al objeto y llegue directamente a la pared
                // que está detrás y obtenga su color sin chocar con el interior del objeto. Así se obtiene un efecto de refracción más o menos
                // limpio según se requiera.
                refrRay.origin = rec.point + refrRay.direction * 0.9;

                HitRecord refrRec;
                vec3 refrColor = vec3(0.05);
                if (mapeoMundo(refrRay, 0.001, 9999.0, refrRec)) {
                    refrColor = getLuzDirecta(refrRec, rec.point);
                }
                // Mezclamos el color del fondo para dar la ilusión de cristal.
                colorFinal = mix(colorFinal, refrColor, 0.90);
            }
        }
    }

    // Corrección de gamma para el color.
    colorFinal = pow(colorFinal, vec3(1.0/2.2));
    FragColor = vec4(colorFinal, 1.0);
}
