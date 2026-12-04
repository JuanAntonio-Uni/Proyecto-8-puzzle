// =====================================================================
//  8-PUZZLE  -  VERSION CON RAYLIB  (C++14, un solo archivo)
//  Modo manual (2 niveles) y modo inteligente (A* + distancia Manhattan)
//  Puntuaciones en "puntuaciones.txt"  (alias puntos fecha)
//
//  POO: abstraccion, encapsulacion, HERENCIA (Nivel, Pantalla) y
//       POLIMORFISMO (metodos virtuales cuadro(), meta(), etc.)
//  Estructuras de datos: priority_queue, unordered_map, vector, map.
//
//  Compilar en Windows (w64devkit / MinGW):
//    g++ puzzle8_raylib.cpp -o puzzle8.exe -std=c++14 -lraylib -lopengl32 -lgdi32 -lwinmm
//  Compilar en Linux:
//    g++ puzzle8_raylib.cpp -o puzzle8 -std=c++14 -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
//
//  NOTA: el texto en pantalla no lleva acentos ni enie porque la fuente
//  por defecto de raylib esta pensada para letras basicas.
// =====================================================================
#include "raylib.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <queue>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>


class Tablero {
public:
    static constexpr int LADO = 3;
    static constexpr int TOTAL = 9;

    // Tablero resuelto clasico: 1 2 3 / 4 5 6 / 7 8 _
    Tablero() {
        for (int i = 0; i < TOTAL; ++i) celdas_[i] = (i + 1) % TOTAL;
    }

    // Tablero con las 9 casillas dadas.
    explicit Tablero(const std::array<int, TOTAL>& celdas) : celdas_(celdas) {}

    // Numero que hay en la casilla i (0 = hueco).
    int obtener(int i) const { return celdas_[i]; }

    // Casilla donde esta la ficha 'ficha'.
    int posicionDe(int ficha) const {
        for (int i = 0; i < TOTAL; ++i)
            if (celdas_[i] == ficha) return i;
        return -1;
    }

    // Casilla donde esta el hueco.
    int posicionVacio() const { return posicionDe(0); }

    // Intercambia dos casillas.
    void intercambiar(int a, int b) { std::swap(celdas_[a], celdas_[b]); }

    // Dos casillas son vecinas si estan arriba/abajo/izquierda/derecha.
    static bool sonAdyacentes(int a, int b) {
        int dist = std::abs(a / LADO - b / LADO) + std::abs(a % LADO - b % LADO);
        return dist == 1;
    }

    // Mueve la ficha de la casilla 'pos' hacia el hueco, si esta pegada a el.
    bool mover(int pos) {
        int vacio = posicionVacio();
        if (!sonAdyacentes(pos, vacio)) return false;
        intercambiar(pos, vacio);
        return true;
    }

    // Todos los tableros alcanzables con UN movimiento legal (sucesores).
    std::vector<Tablero> sucesores() const {
        std::vector<Tablero> resultado;
        int vacio = posicionVacio();
        for (int p = 0; p < TOTAL; ++p) {
            if (sonAdyacentes(p, vacio)) {
                Tablero nuevo = *this;
                nuevo.intercambiar(p, vacio);
                resultado.push_back(nuevo);
            }
        }
        return resultado;
    }

    // Heuristica h(n): suma de distancias Manhattan de cada ficha a su lugar meta.
    int distanciaManhattan(const Tablero& meta) const {
        int posMeta[TOTAL];
        for (int i = 0; i < TOTAL; ++i) posMeta[meta.celdas_[i]] = i;
        int h = 0;
        for (int i = 0; i < TOTAL; ++i) {
            int ficha = celdas_[i];
            if (ficha == 0) continue;
            int d = posMeta[ficha];
            h += std::abs(i / LADO - d / LADO) + std::abs(i % LADO - d % LADO);
        }
        return h;
    }

    // Cuenta parejas de fichas que estan en orden contrario (sin contar el hueco).
    int inversiones() const {
        int cuenta = 0;
        for (int i = 0; i < TOTAL; ++i)
            for (int j = i + 1; j < TOTAL; ++j)
                if (celdas_[i] != 0 && celdas_[j] != 0 && celdas_[i] > celdas_[j]) ++cuenta;
        return cuenta;
    }

    // Hay solucion solo si las inversiones de ambos tableros tienen la misma paridad.
    bool esSolucionable(const Tablero& meta) const {
        return (inversiones() % 2) == (meta.inversiones() % 2);
    }

    bool operator==(const Tablero& otro) const { return celdas_ == otro.celdas_; }

    // Numero unico que identifica al tablero (para tablas rapidas).
    int clave() const {
        int k = 0;
        for (int i = 0; i < TOTAL; ++i) k = k * 9 + celdas_[i];
        return k;
    }

    // Meta 1: hueco al final.  Meta 2: hueco al inicio.
    static Tablero metaNivel(int nivel) {
        if (nivel == 1) return Tablero(std::array<int, TOTAL>{1, 2, 3, 4, 5, 6, 7, 8, 0});
        return Tablero(std::array<int, TOTAL>{0, 1, 2, 3, 4, 5, 6, 7, 8});
    }

    // Revuelve con 'pasos' movimientos legales al azar (siempre queda con solucion).
    Tablero mezclar(int pasos) const {
        Tablero t = *this;
        do {
            int previo = -1;
            for (int p = 0; p < pasos; ++p) {
                int vacio = t.posicionVacio();
                std::vector<int> opciones;
                for (int c = 0; c < TOTAL; ++c)
                    if (sonAdyacentes(c, vacio) && c != previo) opciones.push_back(c);
                int elegida = opciones[std::rand() % opciones.size()];
                t.intercambiar(elegida, vacio);
                previo = vacio;
            }
        } while (t == *this);
        return t;
    }

private:
    std::array<int, TOTAL> celdas_;
};


//  CLASE Solucionador: algoritmo A*  (cola de prioridad + tabla hash)
class Solucionador {
public:
    // Devuelve los tableros desde 'inicio' hasta 'meta'; vacio si no hay solucion.
    static std::vector<Tablero> resolver(const Tablero& inicio, const Tablero& meta) {
        std::vector<Tablero> camino;
        if (!inicio.esSolucionable(meta)) return camino;

        std::vector<Nodo> nodos;
        std::unordered_map<int, int> mejorG;
        std::priority_queue<Pendiente, std::vector<Pendiente>, std::greater<Pendiente>> cola;

        nodos.push_back(Nodo{inicio, 0, -1});
        mejorG[inicio.clave()] = 0;
        cola.push(Pendiente{inicio.distanciaManhattan(meta), 0});

        while (!cola.empty()) {
            // 1. Seleccion: el pendiente con f(n) mas bajo
            Pendiente p = cola.top();
            cola.pop();
            Nodo actual = nodos[p.indice];
            if (actual.g > mejorG[actual.estado.clave()]) continue;

            // Meta alcanzada: reconstruir el camino siguiendo a los padres
            if (actual.estado == meta) {
                for (int i = p.indice; i != -1; i = nodos[i].padre)
                    camino.push_back(nodos[i].estado);
                std::reverse(camino.begin(), camino.end());
                return camino;
            }

            // 2-4. Expansion: generar sucesores y meterlos a la cola con su f(n)
            for (const Tablero& suc : actual.estado.sucesores()) {
                int g = actual.g + 1;
                int k = suc.clave();
                auto it = mejorG.find(k);
                if (it != mejorG.end() && it->second <= g) continue;
                mejorG[k] = g;
                nodos.push_back(Nodo{suc, g, p.indice});
                cola.push(Pendiente{g + suc.distanciaManhattan(meta),
                                    static_cast<int>(nodos.size()) - 1});
            }
        }
        return camino;
    }

private:
    struct Nodo {
        Tablero estado;
        int g;
        int padre;
    };
    struct Pendiente {
        int f;
        int indice;
        bool operator>(const Pendiente& o) const { return f > o.f; }
    };
};


//  CLASE GestorPuntuaciones: archivo de texto "alias puntos fecha"
struct Registro {
    std::string alias;
    int puntos = 0;
    std::string fecha;
};

class GestorPuntuaciones {
public:
    explicit GestorPuntuaciones(const std::string& archivo = "puntuaciones.txt")
        : archivo_(archivo) {}

    // Agrega una linea al final del archivo con la fecha de hoy.
    void guardar(const std::string& alias, int puntos) const {
        std::ofstream f(archivo_, std::ios::app);
        std::time_t ahora = std::time(nullptr);
        char fecha[16];
        std::strftime(fecha, sizeof(fecha), "%d/%m/%Y", std::localtime(&ahora));
        f << alias << ' ' << puntos << ' ' << fecha << '\n';
    }

    // Suma los puntos del mismo alias y ordena de mayor a menor.
    std::vector<Registro> reporteOrdenado() const {
        std::ifstream f(archivo_);
        std::map<std::string, Registro> acumulado;
        std::string alias, fecha;
        int puntos;
        while (f >> alias >> puntos >> fecha) {
            Registro& r = acumulado[alias];
            r.alias = alias;
            r.puntos += puntos;
            r.fecha = fecha;
        }
        std::vector<Registro> lista;
        for (const auto& par : acumulado) lista.push_back(par.second);
        std::sort(lista.begin(), lista.end(),
                  [](const Registro& a, const Registro& b) { return a.puntos > b.puntos; });
        return lista;
    }

private:
    std::string archivo_;
};


class Nivel {
public:
    virtual ~Nivel() = default;
    virtual int numero() const = 0;
    virtual Tablero meta() const = 0;            // tablero que hay que armar
    virtual int pasosMezcla() const = 0;         // que tan revuelto empieza
    virtual int maxSugerencias() const = 0;      // -1 = ilimitadas
    virtual int puntosBase() const = 0;          // puntos con los que se empieza
};

class Nivel1 : public Nivel {
public:
    int numero() const override { return 1; }
    Tablero meta() const override { return Tablero::metaNivel(1); }
    int pasosMezcla() const override { return 30; }
    int maxSugerencias() const override { return -1; }
    int puntosBase() const override { return 1000; }
};

class Nivel2 : public Nivel {
public:
    int numero() const override { return 2; }
    Tablero meta() const override { return Tablero::metaNivel(2); }
    int pasosMezcla() const override { return 60; }
    int maxSugerencias() const override { return 3; }
    int puntosBase() const override { return 2000; }
};


//  CLASE Paleta: los colores del juego
class Paleta {
public:
    static Color fondo() { return Color{20, 24, 40, 255}; }
    static Color ficha() { return Color{70, 140, 220, 255}; }
    static Color hueco() { return Color{30, 30, 45, 255}; }
    static Color resaltado() { return Color{240, 190, 40, 255}; }   // ficha sugerida
    static Color seleccion() { return Color{255, 80, 80, 255}; }    // casilla elegida
    static Color boton() { return Color{60, 90, 160, 255}; }
    static Color botonSobre() { return Color{90, 130, 210, 255}; }
    static Color blanco() { return Color{255, 255, 255, 255}; }
    static Color gris() { return Color{180, 190, 210, 255}; }
    static Color dorado() { return Color{240, 190, 40, 255}; }
};


//  CLASE Dibujo: funciones para dibujar texto, botones y tableros
class Dibujo {
public:
    // Texto con la esquina superior izquierda en (x,y).
    static void texto(const std::string& t, int x, int y, int tam, Color color) {
        DrawText(t.c_str(), x, y, tam, color);
    }

    // Texto centrado en el punto (cx,cy).
    static void textoCentrado(const std::string& t, int cx, int cy, int tam, Color color) {
        int ancho = MeasureText(t.c_str(), tam);
        DrawText(t.c_str(), cx - ancho / 2, cy - tam / 2, tam, color);
    }

    // Dibuja un boton. Devuelve true en el cuadro en que le hacen clic.
    static bool boton(Rectangle r, const std::string& etiqueta) {
        bool encima = CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRounded(r, 0.3f, 8, encima ? Paleta::botonSobre() : Paleta::boton());
        int tam = 22;  // se achica si el texto no cabe
        while (tam > 10 && MeasureText(etiqueta.c_str(), tam) > static_cast<int>(r.width) - 16) --tam;
        textoCentrado(etiqueta, static_cast<int>(r.x + r.width / 2),
                      static_cast<int>(r.y + r.height / 2), tam, Paleta::blanco());
        return encima && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    }

    // Dibuja un tablero 3x3 con la esquina en (x,y) y casillas de 'tam' pixeles.
    // 'resaltada' = casilla en amarillo (sugerencia); 'seleccion' = casilla con marco rojo.
    static void tablero(const Tablero& t, float x, float y, float tam,
                        int resaltada = -1, int seleccion = -1) {
        for (int i = 0; i < Tablero::TOTAL; ++i) {
            float x0 = x + (i % Tablero::LADO) * tam;
            float y0 = y + (i / Tablero::LADO) * tam;
            Rectangle r{x0 + 3, y0 + 3, tam - 6, tam - 6};
            int valor = t.obtener(i);
            if (valor == 0) {
                DrawRectangleRec(r, Paleta::hueco());  // el hueco se pinta oscuro
            } else {
                DrawRectangleRounded(r, 0.15f, 8, i == resaltada ? Paleta::resaltado() : Paleta::ficha());
                textoCentrado(std::to_string(valor), static_cast<int>(x0 + tam / 2),
                              static_cast<int>(y0 + tam / 2), static_cast<int>(tam * 0.45f),
                              Paleta::blanco());
            }
            if (i == seleccion) DrawRectangleLinesEx(r, 4, Paleta::seleccion());
        }
    }

    // Dado el raton en 'm', devuelve la casilla tocada del tablero dibujado en (x,y), o -1.
    static int casillaEn(Vector2 m, float x, float y, float tam) {
        if (m.x < x || m.y < y) return -1;
        int c = static_cast<int>((m.x - x) / tam);
        int r = static_cast<int>((m.y - y) / tam);
        if (c >= Tablero::LADO || r >= Tablero::LADO) return -1;
        return r * Tablero::LADO + c;
    }
};


//  CLASE Gatito
class Gatito {
public:
    // Dibuja el gatito sentado frente a una luna. (x,y) = centro de la base; e = escala.
    static void dibujar(float x, float y, float e) {
        const Color negro{10, 10, 14, 255};
        const Color luna{225, 228, 245, 255};
        const Color verde{60, 220, 90, 255};
        const Color rosa{240, 150, 170, 255};
        const Color bigote{190, 195, 215, 255};

        // La luna de fondo (para que el gato negro se note)
        DrawCircle(px(x, 0, e), py(y, -70, e), 75 * e, luna);

        // Cola (varios segmentos gruesos con puntas redondas)
        const Vector2 cola[4] = {{x + 30 * e, y - 12 * e}, {x + 55 * e, y - 18 * e},
                                 {x + 64 * e, y - 42 * e}, {x + 56 * e, y - 66 * e}};
        for (int i = 0; i < 3; ++i) DrawLineEx(cola[i], cola[i + 1], 10 * e, negro);
        for (int i = 0; i < 4; ++i) DrawCircleV(cola[i], 5 * e, negro);

        // Cuerpo y patitas
        DrawEllipse(px(x, 0, e), py(y, -30, e), 38 * e, 32 * e, negro);
        DrawEllipse(px(x, -14, e), py(y, -4, e), 12 * e, 7 * e, negro);
        DrawEllipse(px(x, 14, e), py(y, -4, e), 12 * e, 7 * e, negro);

        // Cabeza
        DrawCircle(px(x, 0, e), py(y, -85, e), 30 * e, negro);

        // Orejas (con un poquito de rosa adentro)
        triangulo({x - 28 * e, y - 100 * e}, {x - 30 * e, y - 136 * e}, {x - 6 * e, y - 112 * e}, negro);
        triangulo({x + 28 * e, y - 100 * e}, {x + 30 * e, y - 136 * e}, {x + 6 * e, y - 112 * e}, negro);
        triangulo({x - 25 * e, y - 106 * e}, {x - 27 * e, y - 128 * e}, {x - 12 * e, y - 113 * e}, rosa);
        triangulo({x + 25 * e, y - 106 * e}, {x + 27 * e, y - 128 * e}, {x + 12 * e, y - 113 * e}, rosa);

        // Ojos verdes con pupila de rendija y brillito
        for (int lado = -1; lado <= 1; lado += 2) {
            float ox = x + lado * 12 * e;
            DrawEllipse(static_cast<int>(ox), py(y, -88, e), 8 * e, 9 * e, verde);
            DrawEllipse(static_cast<int>(ox), py(y, -88, e), 2.5f * e, 8 * e, negro);
            DrawCircle(static_cast<int>(ox - 3 * e), py(y, -92, e), 1.8f * e, Color{255, 255, 255, 255});
        }

        // Nariz y bigotes
        DrawCircle(px(x, 0, e), py(y, -77, e), 3 * e, rosa);
        for (int lado = -1; lado <= 1; lado += 2) {
            for (int k = -1; k <= 1; ++k) {
                Vector2 ini{x + lado * 12 * e, y - 75 * e};
                Vector2 fin{x + lado * 46 * e, y - (75 - k * 6) * e};
                DrawLineEx(ini, fin, 1.5f * e, bigote);
            }
        }
    }

private:
    // Convierte "centro + desplazamiento escalado" a pixel entero.
    static int px(float x, float dx, float e) { return static_cast<int>(x + dx * e); }
    static int py(float y, float dy, float e) { return static_cast<int>(y + dy * e); }

    // Triangulo que se ve sin importar el orden de los puntos (raylib exige un orden).
    static void triangulo(Vector2 a, Vector2 b, Vector2 c, Color color) {
        DrawTriangle(a, b, c, color);
        DrawTriangle(a, c, b, color);
    }
};


class Pantalla {
public:
    // Lo que devuelve cada cuadro: nada (seguimos aqui), una pantalla nueva, o salir.
    struct Resultado {
        std::unique_ptr<Pantalla> nueva;
        bool salir = false;
    };

    virtual ~Pantalla() = default;

    // Se llama 60 veces por segundo: dibuja la pantalla y atiende clics/teclas.
    virtual Resultado cuadro() = 0;

protected:
    static Resultado quedarse() { return Resultado(); }
    static Resultado ir(std::unique_ptr<Pantalla> destino) {
        Resultado r;
        r.nueva = std::move(destino);
        return r;
    }
    static Resultado cerrar() {
        Resultado r;
        r.salir = true;
        return r;
    }
};

// Fabrica del menu (se define al final; asi las demas pantallas pueden regresar al menu).
std::unique_ptr<Pantalla> crearMenu(const GestorPuntuaciones& puntuaciones);

//  PantallaAlias: el jugador ganó y escribe su alias con el teclado
class PantallaAlias : public Pantalla {
public:
    PantallaAlias(int puntos, int movimientos, int sugerencias, const GestorPuntuaciones& puntuaciones)
        : puntos_(puntos), movimientos_(movimientos), sugerencias_(sugerencias),
          puntuaciones_(puntuaciones) {}

    Resultado cuadro() override {
        leerTeclado();

        Dibujo::textoCentrado("GANASTE!", 400, 110, 70, Paleta::dorado());
        Dibujo::textoCentrado("Movimientos: " + std::to_string(movimientos_) + "   Sugerencias: " +
                              std::to_string(sugerencias_), 400, 200, 22, Paleta::gris());
        Dibujo::textoCentrado("Puntos: " + std::to_string(puntos_), 400, 250, 36, Paleta::blanco());
        Dibujo::textoCentrado("Escribe tu alias y presiona ENTER:", 400, 330, 22, Paleta::gris());

        // Caja de texto con cursor parpadeante
        DrawRectangleLines(250, 360, 300, 50, Paleta::blanco());
        bool cursor = static_cast<int>(GetTime() * 2) % 2 == 0;
        Dibujo::textoCentrado(alias_ + (cursor ? "_" : ""), 400, 385, 30, Paleta::blanco());
        Dibujo::textoCentrado(mensaje_, 400, 430, 18, Paleta::dorado());

        bool guardar = Dibujo::boton(Rectangle{300, 470, 200, 50}, "Guardar");
        if (guardar || IsKeyPressed(KEY_ENTER)) {
            if (alias_.empty()) {  // validacion: el alias no puede ir vacio
                mensaje_ = "Escribe un alias primero";
            } else {
                puntuaciones_.guardar(alias_, puntos_);
                return ir(crearMenu(puntuaciones_));
            }
        }
        return quedarse();
    }

private:
    int puntos_, movimientos_, sugerencias_;
    const GestorPuntuaciones& puntuaciones_;
    std::string alias_;
    std::string mensaje_;

    // Lee las teclas: solo letras, numeros o _, maximo 12 caracteres.
    void leerTeclado() {
        int tecla = GetCharPressed();
        while (tecla > 0) {
            if (tecla < 128 && (std::isalnum(tecla) || tecla == '_') && alias_.size() < 12)
                alias_.push_back(static_cast<char>(tecla));
            tecla = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !alias_.empty()) alias_.pop_back();
    }
};


//  PantallaPuntuaciones: reporte de mayor a menor puntuacion
class PantallaPuntuaciones : public Pantalla {
public:
    explicit PantallaPuntuaciones(const GestorPuntuaciones& puntuaciones)
        : puntuaciones_(puntuaciones), ranking_(puntuaciones.reporteOrdenado()) {}

    Resultado cuadro() override {
        Dibujo::textoCentrado("PUNTUACIONES", 400, 45, 44, Paleta::blanco());
        Dibujo::texto("Jugador", 120, 100, 22, Paleta::gris());
        Dibujo::texto("Puntos", 400, 100, 22, Paleta::gris());
        Dibujo::texto("Ultima partida", 530, 100, 22, Paleta::gris());

        for (std::size_t i = 0; i < ranking_.size() && i < 12; ++i) {
            int y = 140 + static_cast<int>(i) * 32;
            Dibujo::texto(std::to_string(i + 1) + ". " + ranking_[i].alias, 120, y, 22, Paleta::blanco());
            Dibujo::texto(std::to_string(ranking_[i].puntos), 400, y, 22, Paleta::blanco());
            Dibujo::texto(ranking_[i].fecha, 530, y, 22, Paleta::blanco());
        }
        if (ranking_.empty())
            Dibujo::textoCentrado("Aun no hay puntuaciones", 400, 250, 24, Paleta::gris());

        if (Dibujo::boton(Rectangle{300, 535, 200, 45}, "Menu")) return ir(crearMenu(puntuaciones_));
        return quedarse();
    }

private:
    const GestorPuntuaciones& puntuaciones_;
    std::vector<Registro> ranking_;
};

//  PantallaSolucionIA: muestra la solucion de A* paso a paso
class PantallaConfigIA;  // para el boton "Otra configuracion"

class PantallaSolucionIA : public Pantalla {
public:
    PantallaSolucionIA(const std::vector<Tablero>& camino, const Tablero& meta,
                       const GestorPuntuaciones& puntuaciones)
        : camino_(camino), meta_(meta), puntuaciones_(puntuaciones) {}

    Resultado cuadro() override;  // se define despues de PantallaConfigIA

private:
    std::vector<Tablero> camino_;
    Tablero meta_;
    const GestorPuntuaciones& puntuaciones_;
    std::size_t paso_ = 0;
    bool auto_ = false;
    float temporizador_ = 0;
};

// ---------------------------------------------------------------------
//  PantallaConfigIA: el usuario elige inicio y meta del modo inteligente
// ---------------------------------------------------------------------
class PantallaConfigIA : public Pantalla {
public:
    explicit PantallaConfigIA(const GestorPuntuaciones& puntuaciones) : puntuaciones_(puntuaciones) {
        metaIA_ = Tablero();
        inicioIA_ = metaIA_.mezclar(40);
        mensaje_ = "Clic en dos casillas del mismo tablero para intercambiarlas";
    }

    Resultado cuadro() override {
        Dibujo::textoCentrado("MODO INTELIGENTE", 400, 40, 44, Paleta::blanco());
        Dibujo::textoCentrado("INICIO", 180, 115, 28, Paleta::gris());
        Dibujo::textoCentrado("META", 620, 115, 28, Paleta::gris());
        Dibujo::tablero(inicioIA_, 60, 150, 80, -1, seleccionEnMeta_ ? -1 : seleccion_);
        Dibujo::tablero(metaIA_, 500, 150, 80, -1, seleccionEnMeta_ ? seleccion_ : -1);
        Dibujo::texto(mensaje_, 40, 372, 18, Paleta::dorado());

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) clicEnTableros();

        if (Dibujo::boton(Rectangle{40, 400, 200, 45}, "Inicio aleatorio")) {
            inicioIA_ = metaIA_.mezclar(40);
            seleccion_ = -1;
        }
        if (Dibujo::boton(Rectangle{260, 400, 160, 45}, "Meta clasica")) {
            metaIA_ = Tablero::metaNivel(1);
            seleccion_ = -1;
        }
        if (Dibujo::boton(Rectangle{440, 400, 190, 45}, "Meta hueco arriba")) {
            metaIA_ = Tablero::metaNivel(2);
            seleccion_ = -1;
        }
        if (Dibujo::boton(Rectangle{650, 400, 130, 45}, "Meta azar")) {
            metaIA_ = Tablero().mezclar(40);
            seleccion_ = -1;
        }
        if (Dibujo::boton(Rectangle{260, 480, 160, 45}, "Menu")) return ir(crearMenu(puntuaciones_));

        if (Dibujo::boton(Rectangle{40, 480, 200, 45}, "RESOLVER")) {
            if (!inicioIA_.esSolucionable(metaIA_)) {  // validacion antes de correr A*
                mensaje_ = "Sin solucion: la paridad de inicio y meta no coincide";
            } else {
                std::vector<Tablero> camino = Solucionador::resolver(inicioIA_, metaIA_);
                return ir(std::make_unique<PantallaSolucionIA>(camino, metaIA_, puntuaciones_));
            }
        }
        return quedarse();
    }

private:
    const GestorPuntuaciones& puntuaciones_;
    Tablero inicioIA_, metaIA_;
    int seleccion_ = -1;            // casilla seleccionada
    bool seleccionEnMeta_ = false;  // la seleccion es del tablero meta?
    std::string mensaje_;

    // Dos clics en el mismo tablero intercambian esas casillas.
    void clicEnTableros() {
        Vector2 m = GetMousePosition();
        int ci = Dibujo::casillaEn(m, 60, 150, 80);
        int cm = Dibujo::casillaEn(m, 500, 150, 80);
        if (ci < 0 && cm < 0) return;
        bool enMeta = (cm >= 0);
        int c = enMeta ? cm : ci;
        if (seleccion_ >= 0 && seleccionEnMeta_ == enMeta) {
            if (seleccion_ != c) (enMeta ? metaIA_ : inicioIA_).intercambiar(seleccion_, c);
            seleccion_ = -1;  // ya intercambiamos (o se des-selecciono)
        } else {
            seleccion_ = c;
            seleccionEnMeta_ = enMeta;
        }
    }
};

// Ahora que PantallaConfigIA ya existe, se define el cuadro de PantallaSolucionIA.
Pantalla::Resultado PantallaSolucionIA::cuadro() {
    // Modo automatico: avanza un paso cada 0.6 segundos
    if (auto_) {
        temporizador_ += GetFrameTime();
        if (temporizador_ >= 0.6f) {
            temporizador_ = 0;
            if (paso_ + 1 < camino_.size()) ++paso_;
            else auto_ = false;
        }
    }

    Dibujo::texto("SOLUCION PASO A PASO", 40, 35, 34, Paleta::blanco());
    if (!camino_.empty()) {
        const Tablero& actual = camino_[paso_];
        Dibujo::tablero(actual, 40, 110, 130);
        int g = static_cast<int>(paso_);
        int h = actual.distanciaManhattan(meta_);
        Dibujo::texto("Paso " + std::to_string(paso_) + " de " + std::to_string(camino_.size() - 1),
                      500, 395, 24, Paleta::blanco());
        Dibujo::texto("g = " + std::to_string(g) + "   h = " + std::to_string(h) +
                      "   f = " + std::to_string(g + h), 500, 425, 22, Paleta::gris());
        if (camino_.size() == 1)
            Dibujo::texto("El inicio ya es igual a la meta", 500, 455, 18, Paleta::dorado());
    }
    Dibujo::texto("Meta:", 40, 515, 20, Paleta::gris());
    Dibujo::tablero(meta_, 110, 500, 33);

    if (Dibujo::boton(Rectangle{500, 130, 120, 50}, "Anterior")) {
        if (paso_ > 0) --paso_;
        auto_ = false;
    }
    if (Dibujo::boton(Rectangle{640, 130, 120, 50}, "Siguiente")) {
        if (paso_ + 1 < camino_.size()) ++paso_;
        auto_ = false;
    }
    if (Dibujo::boton(Rectangle{500, 195, 260, 50}, "Auto / Pausa")) {
        auto_ = !auto_;
        temporizador_ = 0;
    }
    if (Dibujo::boton(Rectangle{500, 260, 260, 50}, "Otra configuracion"))
        return ir(std::make_unique<PantallaConfigIA>(puntuaciones_));
    if (Dibujo::boton(Rectangle{500, 325, 260, 50}, "Menu")) return ir(crearMenu(puntuaciones_));
    return quedarse();
}

// ---------------------------------------------------------------------
//  PantallaManual: el jugador mueve las fichas con el raton
// ---------------------------------------------------------------------
class PantallaManual : public Pantalla {
public:
    PantallaManual(std::unique_ptr<Nivel> nivel, const GestorPuntuaciones& puntuaciones)
        : nivel_(std::move(nivel)), puntuaciones_(puntuaciones) {
        nuevoJuego();
    }

    Resultado cuadro() override {
        Dibujo::texto("Nivel " + std::to_string(nivel_->numero()), 40, 35, 40, Paleta::blanco());
        Dibujo::tablero(tablero_, 40, 110, 130, sugerida_);

        // Informacion
        Dibujo::texto("Movimientos: " + std::to_string(movimientos_), 500, 335, 24, Paleta::blanco());
        std::string sug = "Sugerencias: " + std::to_string(sugerencias_);
        if (nivel_->maxSugerencias() >= 0) sug += " / " + std::to_string(nivel_->maxSugerencias());
        Dibujo::texto(sug, 500, 365, 24, Paleta::blanco());
        Dibujo::texto(mensaje_, 500, 398, 18, Paleta::dorado());
        Dibujo::texto("Meta:", 500, 430, 22, Paleta::gris());
        Dibujo::tablero(meta_, 500, 458, 38);

        // Clic sobre una ficha
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            int casilla = Dibujo::casillaEn(GetMousePosition(), 40, 110, 130);
            if (casilla >= 0 && tablero_.mover(casilla)) {
                ++movimientos_;
                sugerida_ = -1;
                mensaje_.clear();
                if (tablero_ == meta_) return ir(ganar());
            }
        }

        // Botones
        if (Dibujo::boton(Rectangle{500, 130, 260, 50}, "Nuevo juego")) nuevoJuego();
        if (Dibujo::boton(Rectangle{500, 195, 260, 50}, "Sugerir movimiento")) sugerir();
        if (Dibujo::boton(Rectangle{500, 260, 260, 50}, "Menu")) return ir(crearMenu(puntuaciones_));
        return quedarse();
    }

private:
    std::unique_ptr<Nivel> nivel_;
    const GestorPuntuaciones& puntuaciones_;
    Tablero tablero_, meta_;
    int movimientos_ = 0;
    int sugerencias_ = 0;
    int sugerida_ = -1;  // casilla de la ficha que se sugiere mover
    std::string mensaje_;

    // Prepara una partida nueva revolviendo desde la meta del nivel.
    void nuevoJuego() {
        meta_ = nivel_->meta();
        tablero_ = meta_.mezclar(nivel_->pasosMezcla());
        movimientos_ = 0;
        sugerencias_ = 0;
        sugerida_ = -1;
        mensaje_.clear();
    }

    // Pide a A* el mejor siguiente movimiento y marca la ficha que hay que mover.
    void sugerir() {
        int tope = nivel_->maxSugerencias();
        if (tope >= 0 && sugerencias_ >= tope) {
            mensaje_ = "Ya usaste todas tus sugerencias";
            return;
        }
        std::vector<Tablero> ruta = Solucionador::resolver(tablero_, meta_);
        if (ruta.size() < 2) return;
        // En el siguiente tablero el hueco esta donde hoy vive la ficha que debe moverse.
        sugerida_ = ruta[1].posicionVacio();
        ++sugerencias_;
        mensaje_ = "Mueve la ficha resaltada";
    }

    // Calcula los puntos y crea la pantalla donde se pide el alias.
    std::unique_ptr<Pantalla> ganar() const {
        int puntos = std::max(100, nivel_->puntosBase() - movimientos_ * 10 - sugerencias_ * 100);
        return std::make_unique<PantallaAlias>(puntos, movimientos_, sugerencias_, puntuaciones_);
    }
};

// ---------------------------------------------------------------------
//  PantallaMenu: menu principal
// ---------------------------------------------------------------------
class PantallaMenu : public Pantalla {
public:
    explicit PantallaMenu(const GestorPuntuaciones& puntuaciones) : puntuaciones_(puntuaciones) {}

    Resultado cuadro() override {
        Gatito::dibujar(705, 585, 1.0f);  // gatito en la esquina inferior derecha
        Dibujo::textoCentrado("8-PUZZLE", 400, 75, 80, Paleta::dorado());

        if (Dibujo::boton(Rectangle{250, 170, 300, 50}, "Manual - Nivel 1"))
            return ir(std::make_unique<PantallaManual>(std::make_unique<Nivel1>(), puntuaciones_));
        if (Dibujo::boton(Rectangle{250, 235, 300, 50}, "Manual - Nivel 2"))
            return ir(std::make_unique<PantallaManual>(std::make_unique<Nivel2>(), puntuaciones_));
        if (Dibujo::boton(Rectangle{250, 300, 300, 50}, "Modo inteligente"))
            return ir(std::make_unique<PantallaConfigIA>(puntuaciones_));
        if (Dibujo::boton(Rectangle{250, 365, 300, 50}, "Puntuaciones"))
            return ir(std::make_unique<PantallaPuntuaciones>(puntuaciones_));
        if (Dibujo::boton(Rectangle{250, 430, 300, 50}, "Salir")) return cerrar();
        return quedarse();
    }

private:
    const GestorPuntuaciones& puntuaciones_;
};

// Fabrica del menu (declarada arriba).
std::unique_ptr<Pantalla> crearMenu(const GestorPuntuaciones& puntuaciones) {
    return std::make_unique<PantallaMenu>(puntuaciones);
}

// =====================================================================
//  CLASE Juego: abre la ventana y repite el ciclo principal
// =====================================================================
class Juego {
public:
    // Ciclo principal: en cada cuadro dibuja la pantalla actual (polimorfismo).
    void ejecutar() {
        std::srand(static_cast<unsigned>(std::time(nullptr)));
        InitWindow(ANCHO, ALTO, "8-Puzzle");
        SetTargetFPS(60);
        SetExitKey(KEY_NULL);  // ESC no cierra (se usa el boton Salir o la X de la ventana)

        actual_ = crearMenu(puntuaciones_);
        bool salir = false;
        while (!salir && !WindowShouldClose()) {
            BeginDrawing();
            ClearBackground(Paleta::fondo());
            Pantalla::Resultado r = actual_->cuadro();  // llamada polimorfica
            EndDrawing();

            if (r.salir) salir = true;
            else if (r.nueva) actual_ = std::move(r.nueva);  // cambio de pantalla
        }
        actual_.reset();  // se liberan las pantallas antes de cerrar la ventana
        CloseWindow();
    }

private:
    static constexpr int ANCHO = 800;
    static constexpr int ALTO = 600;
    GestorPuntuaciones puntuaciones_;  // se declara ANTES que actual_ (las pantallas lo usan)
    std::unique_ptr<Pantalla> actual_;
};

// =====================================================================
//  main
// =====================================================================
int main() {
    Juego juego;
    juego.ejecutar();
    return 0;
}
