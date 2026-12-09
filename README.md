# Simulateur graphique d'un rond-point à $n$ branches (C++17 / SDL2)

Simulateur réalisé dans le cadre du cours **« Systèmes d'exploitation : processus et interblocages »**.
Il implémente et anime la modélisation formelle décrite dans [docs/modelisation_rond_point.pdf](docs/modelisation_rond_point.pdf) (hypothèses H1–H8, réseau de Petri coloré temporisé, automate temporisé des feux, règle de crédits $nK - 1$, algorithme du banquier, préemption des véhicules prioritaires et détection d'interblocage), tout en restant paramétrique pour tout nombre de branches $n \ge 3$ ($n \in [3, 12]$ à l'écran).

---

## 1. Fonctionnement général

Le rond-point comporte $n \ge 3$ branches numérotées $B_0, \dots, B_{n-1}$ dans le sens antihoraire ($B_0$ au Nord) reliées par $n$ arcs unidirectionnels $a_0, \dots, a_{n-1}$ de capacité $K$ en file FIFO (H1). Chaque branche dispose d'un passage piéton $c_j$ en retrait et d'un stockage de sortie de capacité $\kappa$ (H2).

Trois politiques d'admission régulent la transition d'entrée $t^{\text{eng}}_j$ :
1. **Sans régulation (`NoRegulation`)** : entrants prioritaires sans limite d'occupation — reproduit l'interblocage cyclique du scénario A (§6.1, §10).
2. **Régulation par crédits (`CreditRegulation`)** : sémaphore compteur $Cr = (nK - 1 - r) \cdot \text{nor} + r \cdot \text{urg}$ garantissant $\sum_k |M(A_k)| \le nK - 1$ (Théorème 1) et donc l'absence d'interblocage (Théorème 2), avec $r = 1$ crédit réservé aux urgences.
3. **Algorithme du banquier (`BankerRegulation`)** : test d'état sûr exact sur les $n$ arcs avant chaque admission (§7).

Le protocole d'urgence (§8) détecte un véhicule prioritaire (ambulance, pompier, police) à la distance $d_d = 100\text{ m}$ ($v_u = 14\text{ m/s}$), marque les inhibitions $U_j$ des entrées normales sur son itinéraire, abrège la phase piétonne active en déclenchant le dégagement $g_c = 6\text{ s}$ (ou passe les branches en `UR`), et donne priorité à $t^{\text{eng,urg}}_j$ sur son crédit réservé.

---

## 2. Architecture en couches et règle de dépendance

```
  UI (SDL2 / SDL2_ttf)  ──►  app (Controller + Repository)  ──►  domain (Métier)  ──►  math (Primitives)
         rb_ui                        rb_app                         rb_domain               rb_math
```

La dépendance est **strictement unidirectionnelle vers le bas**, imposée par CMake (`target_link_libraries(... PRIVATE ...)` et absence d'inclusion transversale) :
- `ui/` n'inclut **aucun** en-tête de `domain/` ni de `math/` ; elle communique uniquement via `app::Command` et lit des instantanés immuables `app::Snapshot`.
- `math/`, `domain/` et `app/` ne contiennent **aucune** dépendance à SDL2.
- `src/main.cpp` est le seul point d'assemblage qui instancie et relie les couches.

---

## 3. Arborescence et rôle des dossiers et fichiers

```
project_simu/
├── CMakeLists.txt              # Définition des 4 bibliothèques statiques (rb_math, rb_domain, rb_app, rb_ui), de rond_point et de rb_tests
├── README.md                   # Documentation du projet
├── assets/fonts/               # Polices TrueType embarquées (LiberationSans-Regular.ttf, LiberationMono-Regular.ttf)
├── docs/                       # Spécification PDF de référence et image d'ambiance visuelle
├── src/
│   ├── main.cpp                # Point d'entrée : instancie Simulation, Repository, Controller, Application
│   ├── math/                   # Couche 1a : primitives génériques (STL uniquement, aucune notion de rond-point)
│   │   ├── petri/
│   │   │   ├── PetriNet.hpp/.cpp               # Réseau P/T, Pre/Post, matrice d'incidence C, équation d'état, P-invariants
│   │   │   └── TimedColoredPetriNet.hpp        # Moteur coloré temporisé (jetons datés, gardes, test/inhibiteur, délais, priorités)
│   │   ├── automata/
│   │   │   └── TimedAutomaton.hpp/.cpp         # Automate temporisé à une horloge (invariants x <= c, remises à zéro, préemption)
│   │   ├── graph/
│   │   │   └── DirectedGraph.hpp/.cpp          # Graphe orienté et détection/extraction de circuit élémentaire par DFS
│   │   ├── banker/
│   │   │   └── Banker.hpp/.cpp                 # Algorithme du banquier (Need, test d'état sûr, séquence sûre)
│   │   ├── scheduling/
│   │   │   └── PriorityScheduler.hpp           # File à priorités avec préemption
│   │   └── verification/
│   │       └── StateSpaceExplorer.hpp/.cpp     # Exploration BFS bornée sur réseau P/T (absence d'interblocage)
│   ├── domain/                 # Couche 1b : modèle métier du rond-point construit sur math/
│   │   ├── RingIndex.hpp                       # Arithmétique modulaire (modulo n) isolée
│   │   ├── RoundaboutConfig.hpp                # Paramètres nominaux (Tableau 5 : tau_a, tau_c, g_v, tau_o, tau_r, g_w, g_c, v_u, d_d)
│   │   ├── Entities.hpp                        # Véhicules, catégories, phases, motifs d'attente, piétons, rapports d'état
│   │   ├── TrafficLightCycle.hpp/.cpp          # Automate temporisé d'une branche (Fig. 3 : VV, VO, TR1, PW, PC, TR2, UR)
│   │   ├── AdmissionPolicy.hpp/.cpp            # Interface Strategy + NoRegulation, CreditRegulation, BankerRegulation
│   │   ├── RoundaboutBuilder.hpp/.cpp          # Construction paramétrique par boucles 0..n-1 des places et transitions (Tableau 3)
│   │   ├── EmergencyProtocol.hpp/.cpp          # Détection à d_d, inhibition U_j, préemption et libération progressive (§8)
│   │   ├── InvariantChecker.hpp/.cpp           # Vérification continue de I1, I2, Théorème 1, I3 et S3
│   │   ├── DeadlockDetector.hpp/.cpp           # Définition formelle du blocage (§6.3) + circuit dans le graphe d'allocation
│   │   └── Simulation.hpp/.cpp                 # Façade métier déterministe (pimpl masquant math/ à app/)
│   ├── app/                    # Couche 2 : découplage UI / domaine
│   │   ├── Commands.hpp                        # std::variant des commandes UI -> logique
│   │   ├── Snapshot.hpp                        # Structures de lecture immuables sans pointeur vers le domaine
│   │   ├── SimulationRepository.hpp/.cpp       # Dépôt stockant le dernier Snapshot publié
│   │   ├── ScenarioCatalog.hpp/.cpp            # Scénarios A, B, C du §10 (arrivées et états initiaux horodatés)
│   │   └── SimulationController.hpp/.cpp       # Exécute les commandes, avance la simulation et publie les Snapshot
│   └── ui/                     # Couche 3 : rendu et interactions SDL2 / SDL2_ttf
│       ├── Palette.hpp                         # Source unique des couleurs (véhicules, états, feux, décors, interface)
│       ├── RoundaboutLayout.hpp/.cpp           # Géométrie paramétrique en n (angles, rayon, îlots triangulaires, poses)
│       ├── Widgets.hpp/.cpp                    # Primitives UI maison (TextRenderer, Button, Stepper, ToggleGroup)
│       ├── Renderer.hpp/.cpp                   # Rendu procédural vue de dessus (pelouse, arbres, îlot, anneau SDL_RenderGeometry)
│       ├── Panels.hpp/.cpp                     # Panneaux contrôles, crédits, invariants I1-I3, banquier, légende et journal
│       └── Application.hpp/.cpp                # Boucle SDL2, raccourcis clavier et gestion souris
└── tests/                      # Exécutable rb_tests (assertions simples sans framework)
    ├── test_main.cpp                           # Point d'entrée des suites de tests
    ├── test_math.cpp                           # Banquier §7, circuit 4 véhicules, P-invariants, CPN, automate, BFS
    ├── test_domain.cpp                         # Exécutions aléatoires n in {3,4,5,6,8,12}, banquier, BFS exhaustif n=3, K=1
    └── test_scenarios.cpp                      # Rejeu chiffré des scénarios A, B, C (§10) et tests contrôleur app/
```

---

## 4. Correspondance concepts du cours ↔ classes du code

| Concept du cours (Tableau 2) | Modèle formel | Classe / structure associée |
|---|---|---|
| Processus (véhicule, piéton) | Jeton coloré $(v, \gamma, d)$ / phase $W_j, P_j$ | `domain::Vehicle`, `domain::VehicleToken`, `domain::PedestrianBranchState` |
| Ressource à $K$ instances | Places $A_k + A^{\text{lib}}_k$ (capacité $K$) | `RoundaboutNet::aPlaces` / `aLibPlaces` dans `domain::RoundaboutBuilder` |
| Verrou (mutex) | Place $C_j$ (1 jeton partagé $X_j, Y_j, P_j$) | `RoundaboutNet::cPlaces`, vérifié par I3 dans `domain::InvariantChecker` |
| Sémaphore compteur | Place de crédits $Cr$ ($(nK-1-r)\cdot\text{nor}+r\cdot\text{urg}$) | `RoundaboutNet::crPlace`, `domain::CreditRegulation` |
| Ordonnanceur à tranches de temps | Automate temporisé à 1 horloge ($F_j, G_j$) | `math::TimedAutomaton`, `domain::TrafficLightCycle` |
| Tâche temps réel et préemption | Couleur `urg`, priorité $\pi$, file préemptive, $U_j$ | `math::PriorityScheduler`, `domain::EmergencyProtocol` |
| Détection d'interblocage | Graphe d'allocation / attente orienté | `math::DirectedGraph`, `domain::DeadlockDetector` |
| Prévention exacte d'interblocage | Algorithme du banquier ($O(mn^2)$) | `math::Banker`, `domain::BankerRegulation` |
| Vérification formelle bornée | Exploration exhaustive d'états accessibles (BFS) | `math::StateSpaceExplorer` |

---

## 5. Compilation et lancement (Linux)

### Prérequis

- Compilateur C++17 (`g++ >= 9` ou `clang++`) et `cmake >= 3.16`
- Pour l'interface graphique (`rond_point`) : paquets de développement **SDL2** et **SDL2_ttf** :
  ```bash
  sudo apt update
  sudo apt install build-essential cmake pkg-config libsdl2-dev libsdl2-ttf-dev
  ```

### Compilation et tests

```bash
cmake -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
# ou directement :
./build/rb_tests
```

> Si `libsdl2-dev` ou `libsdl2-ttf-dev` ne sont pas installés, CMake construit tout de même `rb_math`, `rb_domain`, `rb_app` et `rb_tests`, et affiche un message indiquant que `rb_ui` et `rond_point` sont ignorés jusqu'à l'installation de ces paquets.

### Lancer le simulateur graphique

Une fois compilé avec SDL2 et SDL2_ttf :
```bash
./build/rond_point
```

### Commandes et raccourcis clavier

| Touche / Bouton | Action |
|---|---|
| `Espace` | Pause / Reprendre |
| `N` | Pas à pas (événement suivant) |
| `+` / `-` | Accélérer / ralentir la vitesse de simulation |
| `[` / `]` | Diminuer / augmenter le nombre de branches $n \in [3, 12]$ |
| `V` | Ajouter un véhicule aléatoire |
| `E` | Déclencher une ambulance |
| `1` / `2` / `3` | Charger le scénario A / B / C (§10) |
| `R` | Réinitialiser la simulation |
| `Échap` | Quitter |

---

## 6. Résultats des scénarios §10 et précision numérique

Les tests automatisés (`rb_tests`) vérifient :
- **Scénario A** (`NoRegulation`) : interblocage détecté à $t = 6{,}0\text{ s}$ avec circuit complet à 4 véhicules.
- **Scénario B** (`CreditRegulation`) : refus de $V_2$ et $V_3$ à $1{,}0$ et $1{,}5\text{ s}$, attente de $V_1$ dans $S_2$ égale à $5{,}0\text{ s}$, sortie de $V_3$ de l'anneau à $30{,}0\text{ s}$, $Cr = 2\cdot\text{nor} + 1\cdot\text{urg}$.
- **Scénario C** (`CreditRegulation` + préemption) : détection à $31{,}0\text{ s}$, libération de $c_1$ à $37{,}0\text{ s}$, traversée $T_E = 12{,}0\text{ s}$ exacte.
  *Note sur la précision* : avec $d_d = 100\text{ m}$ et $v_u = 14\text{ m/s}$, le temps d'approche exact vaut $d_d / v_u = 100/14 \approx 7{,}1429\text{ s}$ (soit entrée à $38{,}1429\text{ s}$, sortie à $50{,}1429\text{ s}$, attente de $V_5$ égale à $15{,}1429\text{ s}$), là où le document PDF arrondit $100/14$ au dixième ($7{,}1\text{ s}$, donnant $38{,}1\text{ s}$, $50{,}1\text{ s}$ et $15{,}1\text{ s}$).
- **Exploration exhaustive (`StateSpaceExplorer`)** pour $n = 3, K = 1$ : **8 574 états** accessibles explorés, invariants I1–I3 respectés sur tout le graphe, **0 interblocage**.

---

## 7. Références

1. T. Murata, *"Petri Nets: Properties, Analysis and Applications"*, Proceedings of the IEEE, 77(4):541–580, 1989.
2. K. Jensen, L. M. Kristensen, *Coloured Petri Nets: Modelling and Validation of Concurrent Systems*, Springer, 2009.
3. R. Alur, D. L. Dill, *"A theory of timed automata"*, Theoretical Computer Science, 126(2):183–235, 1994.
4. G. Behrmann, A. David, K. G. Larsen, *"A Tutorial on Uppaal"*, LNCS 3185, p. 200–236, 2004.
5. E. G. Coffman, M. J. Elphick, A. Shoshani, *"System Deadlocks"*, ACM Computing Surveys, 3(2):67–78, 1971.
6. E. W. Dijkstra, *Een algorithme ter voorkoming van de dodelijke omarming*, EWD108, 1965.
7. L. Sha, R. Rajkumar, J. P. Lehoczky, *"Priority Inheritance Protocols: An Approach to Real-Time Synchronization"*, IEEE Transactions on Computers, 39(9):1175–1185, 1990.
8. L. Lamport, *Specifying Systems: The TLA+ Language and Tools for Hardware and Software Engineers*, Addison-Wesley, 2002.
