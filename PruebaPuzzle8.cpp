
//  8-PUZZLE

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>   // para Sleep()
#else
#include <unistd.h>    // para usleep()
#endif
#include <unordered_map>
#include <vector>


//  CLASE Tablero: un tablero 3x3 (un "estado"). El 0 es el hueco.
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

// =====================================================================
//  CLASE Solucionador: algoritmo A*  (cola de prioridad + tabla hash)
// =====================================================================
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

// =====================================================================
//  CLASE GestorPuntuaciones: archivo de texto "alias puntos fecha"
// =====================================================================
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

// =====================================================================
//  CLASE Entrada: leer del teclado con validaciones (nada "truena")
// =====================================================================
class Entrada {
public:
    // Muestra un mensaje y lee una linea (sin espacios en los extremos).
    static std::string leerLinea(const std::string& mensaje) {
        std::cout << mensaje << std::flush;
        std::string s;
        if (!std::getline(std::cin, s)) std::exit(0);  // se cerro la entrada
        std::size_t ini = s.find_first_not_of(" \t\r");
        if (ini == std::string::npos) return "";
        std::size_t fin = s.find_last_not_of(" \t\r");
        return s.substr(ini, fin - ini + 1);
    }

    // Pasa a minusculas.
    static std::string minusculas(std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    // Convierte texto a entero SOLO si son puras cifras (max 4).
    static bool aEntero(const std::string& s, int& valor) {
        if (s.empty() || s.size() > 4) return false;
        for (char c : s)
            if (!std::isdigit(static_cast<unsigned char>(c))) return false;
        valor = std::stoi(s);
        return true;
    }

    // Pide una opcion entre minimo y maximo hasta que sea valida.
    static int leerOpcion(int minimo, int maximo) {
        while (true) {
            int v;
            if (aEntero(leerLinea("Opcion: "), v) && v >= minimo && v <= maximo) return v;
            std::cout << "Opcion no valida. Escribe un numero del " << minimo << " al "
                      << maximo << ".\n";
        }
    }

    // Pide un alias: solo letras, numeros o _, de 1 a 12 caracteres.
    static std::string leerAlias() {
        while (true) {
            std::string a = leerLinea("Escribe tu alias (letras/numeros, max 12): ");
            bool ok = !a.empty() && a.size() <= 12;
            for (char c : a)
                if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') ok = false;
            if (ok) return a;
            std::cout << "Alias no valido (sin espacios ni simbolos raros).\n";
        }
    }

    // Espera un Enter.
    static void pausar() { leerLinea("\nPresiona Enter para continuar..."); }

    // Pide 9 casillas (0 o _ = hueco) y valida que sean distintas, del 0 al 8.
    static Tablero leerTablero(const std::string& nombre) {
        while (true) {
            std::string s = leerLinea("Escribe las 9 casillas de " + nombre +
                                      " fila por fila (0 o _ = hueco)\n"
                                      "Ejemplo: 1 2 3 4 5 6 7 8 0\n> ");
            std::array<int, Tablero::TOTAL> c{};
            std::set<int> vistos;
            int n = 0;
            bool ok = true;
            for (char ch : s) {
                if (std::isspace(static_cast<unsigned char>(ch)) || ch == ',') continue;
                int v;
                if (ch == '_') v = 0;
                else if (ch >= '0' && ch <= '8') v = ch - '0';
                else { ok = false; break; }
                if (n >= Tablero::TOTAL) { ok = false; break; }
                c[n++] = v;
                vistos.insert(v);
            }
            if (ok && n == Tablero::TOTAL && vistos.size() == Tablero::TOTAL) return Tablero(c);
            std::cout << "Entrada invalida: deben ser 9 numeros DISTINTOS del 0 al 8.\n";
        }
    }
};

// =====================================================================
//  CLASE Vista: dibuja con simbolos de terminal (+ - |)
// =====================================================================
class Vista {
public:
    // Espera 'ms' milisegundos (sin usar <thread>, para que compile en cualquier MinGW).
    static void esperar(int ms) {
#ifdef _WIN32
        Sleep(ms);
#else
        usleep(ms * 1000);
#endif
    }

    // Borra la pantalla de la terminal.
    static void limpiar() {
#ifdef _WIN32
        std::system("cls");
#else
        std::system("clear");
#endif
    }

    // Devuelve las 7 lineas de texto que dibujan un tablero.
    // La ficha 'resaltada' se muestra como *N*.
    static std::vector<std::string> lineasTablero(const Tablero& t, int resaltada = -1) {
        const std::string sep = "+---+---+---+";
        std::vector<std::string> lineas{sep};
        for (int r = 0; r < Tablero::LADO; ++r) {
            std::string fila = "|";
            for (int c = 0; c < Tablero::LADO; ++c) {
                int v = t.obtener(r * Tablero::LADO + c);
                std::string celda;
                if (v == 0) celda = "   ";
                else if (v == resaltada) celda = "*" + std::to_string(v) + "*";
                else celda = " " + std::to_string(v) + " ";
                fila += celda + "|";
            }
            lineas.push_back(fila);
            lineas.push_back(sep);
        }
        return lineas;
    }

    // Muestra dos tableros lado a lado con sus titulos.
    static void mostrarDos(const Tablero& a, const std::string& tituloA, const Tablero& b,
                           const std::string& tituloB, int resaltadaA = -1) {
        std::vector<std::string> la = lineasTablero(a, resaltadaA);
        std::vector<std::string> lb = lineasTablero(b);
        std::cout << "\n  " << std::left << std::setw(21) << tituloA << tituloB << "\n";
        for (std::size_t i = 0; i < la.size(); ++i)
            std::cout << "  " << la[i] << "        " << lb[i] << "\n";
        std::cout << "\n";
    }
};

// =====================================================================
//  JERARQUIA Nivel  (HERENCIA + POLIMORFISMO)
//  Clase base abstracta: define QUE debe saber un nivel.
//  Cada nivel hijo decide COMO lo hace.
// =====================================================================
class Nivel {
public:
    virtual ~Nivel() = default;
    virtual int numero() const = 0;
    virtual Tablero meta() const = 0;            // tablero que hay que armar
    virtual int pasosMezcla() const = 0;         // que tan revuelto empieza
    virtual int maxSugerencias() const = 0;      // -1 = ilimitadas
    virtual int puntosBase() const = 0;          // puntos con los que se empieza
    virtual std::string descripcion() const = 0; // para el menu
};

class Nivel1 : public Nivel {
public:
    int numero() const override { return 1; }
    Tablero meta() const override { return Tablero::metaNivel(1); }
    int pasosMezcla() const override { return 30; }
    int maxSugerencias() const override { return -1; }
    int puntosBase() const override { return 1000; }
    std::string descripcion() const override { return "hueco al final, sugerencias ilimitadas"; }
};

class Nivel2 : public Nivel {
public:
    int numero() const override { return 2; }
    Tablero meta() const override { return Tablero::metaNivel(2); }
    int pasosMezcla() const override { return 60; }
    int maxSugerencias() const override { return 3; }
    int puntosBase() const override { return 2000; }
    std::string descripcion() const override { return "hueco al inicio, solo 3 sugerencias"; }
};

// =====================================================================
//  JERARQUIA Modo  (HERENCIA + POLIMORFISMO)
//  El menu llama a ejecutar() sin saber cual modo es: cada hijo hace lo suyo.
// =====================================================================
class Modo {
public:
    virtual ~Modo() = default;
    virtual std::string titulo() const = 0;  // texto que sale en el menu
    virtual void ejecutar() = 0;             // lo que hace el modo
};

// ---------------------------------------------------------------------
//  ModoManual: el jugador mueve las fichas escribiendo su numero
// ---------------------------------------------------------------------
class ModoManual : public Modo {
public:
    ModoManual(std::unique_ptr<Nivel> nivel, const GestorPuntuaciones& puntuaciones)
        : nivel_(std::move(nivel)), puntuaciones_(puntuaciones) {}

    std::string titulo() const override {
        return "Modo manual - Nivel " + std::to_string(nivel_->numero()) + " (" +
               nivel_->descripcion() + ")";
    }

    // Ciclo del juego: dibujar, leer comando, procesarlo.
    void ejecutar() override {
        nuevoJuego();
        bool seguir = true;
        while (seguir) {
            dibujar();
            seguir = procesar(Entrada::minusculas(Entrada::leerLinea("> ")));
        }
    }

private:
    std::unique_ptr<Nivel> nivel_;
    const GestorPuntuaciones& puntuaciones_;
    Tablero tablero_, meta_;
    int movimientos_ = 0;
    int sugerencias_ = 0;
    int sugerida_ = -1;  // numero de la ficha sugerida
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

    // Dibuja toda la pantalla del juego.
    void dibujar() const {
        Vista::limpiar();
        std::cout << "=== MODO MANUAL - NIVEL " << nivel_->numero() << " ===\n";
        Vista::mostrarDos(tablero_, "TABLERO", meta_, "META", sugerida_);
        std::cout << "Movimientos: " << movimientos_ << "   Sugerencias: " << sugerencias_;
        if (nivel_->maxSugerencias() >= 0) std::cout << " / " << nivel_->maxSugerencias();
        std::cout << "\n";
        if (!mensaje_.empty()) std::cout << ">> " << mensaje_ << "\n";
        std::cout << "\nEscribe el NUMERO de la ficha a mover (1-8)\n"
                  << "   s = sugerir movimiento   n = nuevo juego   m = menu\n";
    }

    // Pide a A* el mejor siguiente movimiento y recuerda cual ficha mover.
    void sugerir() {
        int tope = nivel_->maxSugerencias();
        if (tope >= 0 && sugerencias_ >= tope) {
            mensaje_ = "Ya usaste todas tus sugerencias de este nivel.";
            return;
        }
        std::vector<Tablero> ruta = Solucionador::resolver(tablero_, meta_);
        if (ruta.size() < 2) return;
        // El hueco del siguiente tablero esta donde vive la ficha que debe moverse.
        sugerida_ = tablero_.obtener(ruta[1].posicionVacio());
        ++sugerencias_;
        mensaje_ = "Mueve la ficha *" + std::to_string(sugerida_) + "*";
    }

    // Interpreta el comando escrito. Devuelve false cuando hay que salir del modo.
    bool procesar(const std::string& cmd) {
        mensaje_.clear();
        if (cmd == "m") return false;
        if (cmd == "n") { nuevoJuego(); return true; }
        if (cmd == "s") { sugerir(); return true; }

        int ficha;
        if (Entrada::aEntero(cmd, ficha) && ficha >= 1 && ficha <= 8) {
            if (tablero_.mover(tablero_.posicionDe(ficha))) {
                ++movimientos_;
                sugerida_ = -1;
                if (tablero_ == meta_) {
                    ganar();
                    return false;
                }
            } else {
                mensaje_ = "La ficha " + std::to_string(ficha) + " no esta junto al hueco.";
            }
        } else {
            mensaje_ = "Comando no valido.";
        }
        return true;
    }

    // Calcula los puntos, los guarda con el alias y termina la partida.
    void ganar() const {
        int puntos = std::max(100, nivel_->puntosBase() - movimientos_ * 10 - sugerencias_ * 100);
        Vista::limpiar();
        Vista::mostrarDos(tablero_, "TABLERO", meta_, "META");
        std::cout << "*** GANASTE! ***\nMovimientos: " << movimientos_
                  << "   Sugerencias: " << sugerencias_ << "\nPuntos: " << puntos << "\n\n";
        puntuaciones_.guardar(Entrada::leerAlias(), puntos);
        Entrada::pausar();
    }
};

// ---------------------------------------------------------------------
//  ModoInteligente: el usuario elige inicio y meta, A* resuelve y se
//  muestra paso a paso
// ---------------------------------------------------------------------
class ModoInteligente : public Modo {
public:
    std::string titulo() const override { return "Modo inteligente (A* resuelve por ti)"; }

    void ejecutar() override {
        Vista::limpiar();
        std::cout << "=== MODO INTELIGENTE ===\n\n";
        Tablero meta = pedirMeta();
        Tablero inicio = pedirInicio(meta);

        Vista::mostrarDos(inicio, "INICIO", meta, "META");
        std::vector<Tablero> camino = Solucionador::resolver(inicio, meta);
        if (camino.empty()) {
            std::cout << "Este inicio NO tiene solucion para esa meta (la paridad no coincide).\n";
            Entrada::pausar();
            return;
        }
        reproducir(camino, meta);
    }

private:
    // Pregunta cual sera la meta.
    Tablero pedirMeta() const {
        std::cout << "Elige la META:\n 1. Clasica (1 2 3 / 4 5 6 / 7 8 _)\n"
                  << " 2. Hueco arriba (_ 1 2 / 3 4 5 / 6 7 8)\n 3. Aleatoria\n"
                  << " 4. Escribirla yo\n";
        int op = Entrada::leerOpcion(1, 4);
        if (op == 1) return Tablero::metaNivel(1);
        if (op == 2) return Tablero::metaNivel(2);
        if (op == 3) return Tablero().mezclar(40);
        return Entrada::leerTablero("la META");
    }

    // Pregunta el punto de inicio (el aleatorio sale revolviendo la meta: siempre tiene solucion).
    Tablero pedirInicio(const Tablero& meta) const {
        std::cout << "\nElige el INICIO:\n 1. Aleatorio\n 2. Escribirlo yo\n";
        int op = Entrada::leerOpcion(1, 2);
        if (op == 1) return meta.mezclar(40);
        return Entrada::leerTablero("el INICIO");
    }

    // Muestra la solucion paso a paso (Enter = siguiente, b = anterior, a = automatico).
    void reproducir(const std::vector<Tablero>& camino, const Tablero& meta) const {
        std::size_t i = 0;
        while (true) {
            mostrarPaso(camino, i, meta);
            if (i + 1 == camino.size()) {
                std::cout << "Meta alcanzada en " << i << " movimientos.\n";
                Entrada::pausar();
                return;
            }
            std::string cmd = Entrada::minusculas(
                Entrada::leerLinea("[Enter]=siguiente  b=anterior  a=automatico  q=salir > "));
            if (cmd == "q") return;
            if (cmd == "b" && i > 0) --i;
            else if (cmd == "a") {
                while (i + 1 < camino.size()) {
                    Vista::esperar(700);
                    ++i;
                    mostrarPaso(camino, i, meta);
                }
            } else if (cmd.empty()) ++i;
        }
    }

    // Dibuja el paso i con sus valores g, h y f.
    void mostrarPaso(const std::vector<Tablero>& camino, std::size_t i, const Tablero& meta) const {
        Vista::limpiar();
        std::cout << "=== SOLUCION PASO A PASO ===\n";
        Vista::mostrarDos(camino[i], "ESTADO ACTUAL", meta, "META");
        int g = static_cast<int>(i);
        int h = camino[i].distanciaManhattan(meta);
        std::cout << "Paso " << i << " de " << camino.size() - 1 << "\n"
                  << "g = " << g << "   h = " << h << "   f = " << g + h << "\n\n";
    }
};

// ---------------------------------------------------------------------
//  ModoPuntuaciones: reporte de jugadores de mayor a menor puntuacion
// ---------------------------------------------------------------------
class ModoPuntuaciones : public Modo {
public:
    explicit ModoPuntuaciones(const GestorPuntuaciones& puntuaciones) : puntuaciones_(puntuaciones) {}

    std::string titulo() const override { return "Ver puntuaciones"; }

    void ejecutar() override {
        Vista::limpiar();
        std::cout << "=== PUNTUACIONES (mayor a menor) ===\n\n";
        std::vector<Registro> lista = puntuaciones_.reporteOrdenado();
        if (lista.empty()) {
            std::cout << "Aun no hay puntuaciones.\n";
        } else {
            std::cout << std::left << std::setw(5) << "#" << std::setw(16) << "Jugador"
                      << std::setw(10) << "Puntos" << "Ultima partida\n"
                      << std::string(46, '-') << "\n";
            for (std::size_t i = 0; i < lista.size(); ++i)
                std::cout << std::left << std::setw(5) << i + 1 << std::setw(16) << lista[i].alias
                          << std::setw(10) << lista[i].puntos << lista[i].fecha << "\n";
        }
        Entrada::pausar();
    }

private:
    const GestorPuntuaciones& puntuaciones_;
};

// =====================================================================
//  CLASE Menu: guarda una lista de Modo* y los ejecuta (polimorfismo)
// =====================================================================
class Menu {
public:
    Menu() {
        modos_.push_back(std::make_unique<ModoManual>(std::make_unique<Nivel1>(), puntuaciones_));
        modos_.push_back(std::make_unique<ModoManual>(std::make_unique<Nivel2>(), puntuaciones_));
        modos_.push_back(std::make_unique<ModoInteligente>());
        modos_.push_back(std::make_unique<ModoPuntuaciones>(puntuaciones_));
    }

    // Muestra el menu en bucle hasta que el usuario elija salir.
    void ejecutar() {
        while (true) {
            Vista::limpiar();
            std::cout << "+-----------------------------+\n"
                      << "|          8 - PUZZLE         |\n"
                      << "+-----------------------------+\n\n";
            for (std::size_t i = 0; i < modos_.size(); ++i)
                std::cout << " " << i + 1 << ". " << modos_[i]->titulo() << "\n";
            std::cout << " 0. Salir\n\n";
            int op = Entrada::leerOpcion(0, static_cast<int>(modos_.size()));
            if (op == 0) break;
            modos_[op - 1]->ejecutar();  // llamada polimorfica
        }
        std::cout << "Hasta luego!\n";
    }

private:
    GestorPuntuaciones puntuaciones_;  // se declara ANTES para que exista cuando se crean los modos
    std::vector<std::unique_ptr<Modo>> modos_;
};

// =====================================================================
//  main
// =====================================================================
int main() {
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    Menu menu;
    menu.ejecutar();
    return 0;
}