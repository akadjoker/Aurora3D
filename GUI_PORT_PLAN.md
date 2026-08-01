# Plano de Porte do GUI do Irrlicht para Aurora3D

## 1. Objectivo

Criar uma biblioteca de GUI **separada** dentro do projecto Aurora3D, reaproveitando a arquitectura madura do Irrlicht (`tmp/irr`) mas com nomes curtos e renderizando com o `BatchRenderer` já existente. O trabalho é incremental: uma classe de cada vez, com testes desde o primeiro widget.

## 2. Filosofia de nomes

O Irrlicht usa prefixos como `IGUIElement` / `CGUIElement` porque vive num engine grande onde `Element` seria ambíguo. Aqui a lib é separada, por isso podemos usar nomes directos:

| Irrlicht | Nome AuroraUI |
|----------|----------------|
| `IGUIEnvironment` | `Environment` |
| `IGUIElement` | `Element` |
| `IGUIButton` | `Button` |
| `IGUIWindow` | `Window` |
| `IGUIStaticText` | `StaticText` |
| `IGUICheckBox` | `CheckBox` |
| `IGUISkin` | `Skin` |
| `IGUIFont` | `Font` |
| `IGUISpriteBank` | `SpriteBank` |
| `SEvent` (parte GUI) | `Event` |
| `EGUI_EVENT_TYPE` | `EventType` |

Tudo vive no namespace `Aurora::UI` (`Aurora::UI::Button`, `Aurora::UI::Environment`, ...).

## 2.1. Reutilizar tipos do engine

A `Aurora::Math` já tem bons tipos base. Vamos usá-los e complementar só o que falta:

- **`Aurora::Vec2`** — já existe (float). UI precisa de coordenadas em pixels, por isso adicionamos **`Aurora::Vec2i`** (ou `IntVec2`) a `Math.h`.
- **`Aurora::Rectangle<T>` / `Aurora::IntRect`** — já existem (`x, y, width, height`). UI vai usar directamente `Aurora::IntRect`. O Irrlicht usa `UpperLeftCorner/LowerRightCorner`; adaptamos o código nesse padrão (`x`, `y`, `x+width`, `y+height`).
- **`Aurora::Color`** — **não existe**. Adicionamos a `Math.h` (ou novo `Aurora/Color.h`) com ARGB, `interpolate`, pack/unpack, e conversão para o formato do `BatchRenderer`.

Assim a UI não inventa tipos próprios para coisas que o engine já devia ter.

## 3. Arquitectura

```
GUI/
├── include/Aurora/UI/
│   ├── Environment.h      # árvore de widgets + fábrica
│   ├── Element.h          # base de todos os widgets
│   ├── Skin.h             # cores, tamanhos, fontes, draw helpers
│   ├── Font.h             # wrapper sobre BitmapFont / BatchRenderer text
│   ├── SpriteBank.h       # sprites/ícones da skin
│   └── Widgets/
│       ├── Button.h
│       ├── StaticText.h
│       ├── Window.h
│       ├── CheckBox.h
│       ├── Image.h
│       └── ...
└── src/
    ├── Environment.cpp
    ├── Element.cpp
    ├── Skin.cpp
    ├── Font.cpp
    ├── SpriteBank.cpp
    └── Widgets/
        ├── Button.cpp
        ├── StaticText.cpp
        ├── Window.cpp
        ├── CheckBox.cpp
        └── ...
```

A biblioteca é independente do SDL: recebe input através de `Aurora::Platform::Input` (ou de um adaptador genérico) e desenha exclusivamente via `Aurora::BatchRenderer`.

## 4. Mapeamento Irrlicht → Aurora

| Irrlicht | Aurora equivalente | Notas |
|----------|----------------------|-------|
| `core::rect<s32>` | `Aurora::IntRect` | `x, y, width, height` — adaptar `UpperLeft/LowerRight` |
| `core::position2d<s32>` | `Aurora::Vec2i` | Pixel-perfect UI (a adicionar a Math.h) |
| `video::SColor` | `Aurora::Color` | ARGB (a adicionar a Math.h) |
| `video::IVideoDriver::draw2DRectangle` | `BatchRenderer::DrawRect` | Fase 1 flat, fase 2 gradiente |
| `video::IVideoDriver::draw2DImage` | `BatchRenderer::DrawTexture` | Já suporta src rect |
| `IGUIFont` | `Aurora::UI::Font` | Wrapper do BatchRenderer text ou bitmap font |
| `IGUISpriteBank` | `Aurora::UI::SpriteBank` | Rects numa textura |
| `SEvent` / `EET_*` | `Aurora::UI::Event` | Enum simplificado |
| `io::IFileSystem` | `Aurora::FileSystem` | Já existe |

## 5. Extensões ao BatchRenderer

A Skin do Irrlicht desenha rectângulos com gradiente. Vamos fazer em duas fases:

1. **Fase 1 (flat):** tudo com cores sólidas — suficiente para provar o conceito.
2. **Fase 2:** adicionar `BatchRenderer::DrawRectGradient(...)` com cor por vértice.

Não bloqueamos o porte dos widgets à espera do gradiente.

## 6. Primeiras classes a criar (ordem recomendada)

### 6.1 Tipos auxiliares

- **`Aurora::Vec2i`** — adicionar a `Math.h` (int x, y).
- **`Aurora::Color`** — adicionar a `Math.h` (u8 r, g, b, a; métodos `interpolate`, `toRGBA()`, pack/unpack).
- **`Aurora::UI::Rect`** — alias/utilitários sobre `Aurora::IntRect` se necessário (`isPointInside`, `clipAgainst`, getters `left/right/top/bottom`).

### 6.2 Element (base)

Campos essenciais:
- `Aurora::IntRect AbsoluteRect, AbsoluteClippingRect`
- `Aurora::IntRect RelativeRect`
- `Element* Parent`
- `std::vector<Element*> Children`
- `int ID`
- `bool Visible, Enabled`
- `std::string Text`

Métodos essenciais:
- `updateAbsolutePosition()`
- `addChild / removeChild`
- `draw()` virtual → desenha a si e os filhos
- `onEvent(const Event&)` virtual → propagação
- `bringToFront / sendToBack`

### 6.3 Event

```cpp
namespace Aurora::UI {

enum class EventType {
    MousePressed,
    MouseReleased,
    MouseMoved,
    MouseWheel,
    KeyPressed,
    KeyReleased,
    Character,
    ElementFocused,
    ElementFocusLost,
    ElementHovered,
    ElementLeft,
    ButtonClicked
};

struct Event {
    EventType type;
    Element* caller;
    int mouseX, mouseY;
    int mouseButton;
    int keyCode;
    int character;
};

} // namespace Aurora::UI
```

### 6.4 Skin

Simplificar o `CGUISkin` para usar `Aurora::BatchRenderer`:
- Arrays `Colors[ColorCount]`, `Sizes[SizeCount]`, `Icons[IconCount]`.
- Métodos `drawButtonPaneStandard`, `drawButtonPanePressed`, `drawSunkenPane`, `drawWindowBackground`, etc.
- Cada método traduz as chamadas Irrlicht para `BatchRenderer::DrawRect`.
- Inicializar com tema flat estilo Windows Classic.

### 6.5 Font

Na fase 1, usar directamente `BatchRenderer::DrawText` (fonte 8x8 embutida). Depois portar bitmap font real.

### 6.6 Environment

- Raiz da árvore (`RootElement`).
- Apontador para `BatchRenderer` e para `Skin`.
- Fábrica: `addButton`, `addWindow`, `addStaticText`, ...
- Gestão de focus e hover.
- `update()` → converte estado do `Input` em `Event` e envia para a árvore.
- `drawAll()` → `RootElement->draw()`.

### 6.7 Primeiro widget: Button

Portar `CGUIButton` com nomes curtos:
- Usar `Event` em vez de `SEvent`.
- Usar `Skin` e `BatchRenderer` em vez de `IVideoDriver`.
- Estados: normal, hovered, pressed, disabled.
- Suporte para texto, imagem, push-button.

## 7. Primeiro teste: `GUIDemo`

Criar `Demos/GUI/src/main.cpp` que:
1. Cria janela SDL.
2. Inicializa `BatchRenderer` com projeção ortográfica 2D.
3. Inicializa `Aurora::UI::Environment` ligado ao `BatchRenderer`.
4. Adiciona um `Button` e um `StaticText`.
5. No loop:
   - `Input::Update()`
   - `env.update(dt)`
   - limpa ecrã
   - `env.drawAll()`
   - swap buffers

Testa hover, click e texto centrado.

## 8. Integração com CMake

```cmake
set(UI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/GUI)
set(UI_INCLUDE_DIR ${UI_DIR}/include)

set(UI_SOURCES
    ${UI_DIR}/src/Element.cpp
    ${UI_DIR}/src/Environment.cpp
    ${UI_DIR}/src/Skin.cpp
    ${UI_DIR}/src/Font.cpp
    ${UI_DIR}/src/Widgets/Button.cpp
    ${UI_DIR}/src/Widgets/StaticText.cpp
    # ...
)

add_library(AuroraUI STATIC ${UI_SOURCES})
target_include_directories(AuroraUI PUBLIC ${UI_INCLUDE_DIR})
target_link_libraries(AuroraUI Aurora)

add_executable(GUIDemo ${CMAKE_CURRENT_SOURCE_DIR}/Demos/GUI/src/main.cpp)
target_link_libraries(GUIDemo Aurora AuroraPlatform AuroraUI)
```

A AuroraUI depende só de `Aurora`, nunca do SDL directamente.

## 9. Roadmap incremental

### Sprint 0 — Fundação
- [ ] Adicionar `Aurora::Vec2i` e `Aurora::Color` a `Render/include/Aurora/Math.h`.
- [ ] Criar `GUI/include/Aurora/UI/` e `GUI/src/`.
- [ ] `Aurora::UI::Rect` utilitários sobre `Aurora::IntRect`.
- [ ] `Event`.
- [ ] `Element` base.
- [ ] `Environment` vazio.
- [ ] `Skin` flat: cores e tamanhos, métodos stub.

### Sprint 1 — Primeiro widget + teste
- [ ] `Button` com texto, hover, click.
- [ ] Demo `GUIDemo` com um botão.
- [ ] Testar compilação e interacção.

### Sprint 2 — Widgets essenciais
- [ ] `StaticText`
- [ ] `Window` (título + área cliente)
- [ ] `CheckBox`
- [ ] Actualizar demo.

### Sprint 3 — Input completo
- [ ] Mapear todo o `Input` para `Event`.
- [ ] Focus, tab order, captura de eventos.

### Sprint 4 — Visual Irrlicht
- [ ] Portar desenho 3D dos painéis do `CGUISkin`.
- [ ] Adicionar gradiente no `BatchRenderer`.
- [ ] `Font` com bitmap font real.
- [ ] `SpriteBank` para ícones.

### Sprint 5 — Widgets avançados
- [ ] `EditBox`
- [ ] `ScrollBar`
- [ ] `ListBox`
- [ ] `ComboBox`
- [ ] `TabControl`

### Sprint 6 — Serialização (opcional)
- [ ] Guardar/carregar layout em XML/JSON usando `Aurora::FileSystem`.

## 10. Regras de ouro

1. **Não modificar `tmp/irr`.** Usar só como referência/cópia.
2. **Namespace `Aurora::UI`, nomes curtos.** `Button`, `Window`, `Skin`, etc.
3. **Não tocar no BatchRenderer além do necessário.** Primeiro flat, depois gradiente.
4. **Um widget por sprint**, com demo/teste próprio.
5. **Sem dependência de SDL na UI.** Input via `Event` alimentado por quem usa.
6. **Usar tipos Aurora:** `Aurora::IntRect`, `Aurora::Vec2i`, `Aurora::Color`, etc., em vez de `core::*` do Irrlicht.
7. **Manter compatibilidade conceptual Irrlicht** para portar widgets quase mecanicamente.

## 11. Próximo passo imediato

Se quiseres avançar, começamos pelos tipos auxiliares (`Point`, `Rect`, `Color`), a base `Element`, o `Skin` flat e o `Environment`. Depois um `Button` funcional e o primeiro demo.


O Irrlicht 1.8.x tem estes widgets principais:

**Básicos**
- `Button` ✅ (já temos)
- `StaticText` ✅ (já temos)
- `CheckBox` ✅ (já temos)
- `Window` ✅ (já temos)
- `Image`
- `EditBox` (input texto)
- `ComboBox` / `ListBox`
- `ScrollBar`

**Menus / diálogos**
- `ContextMenu` / `Menu` / `ToolBar`
- `MessageBox`
- `FileOpenDialog`
- `ColorSelectDialog`

**Avançados**
- `TabControl` / `Tab`
- `Table`
- `TreeView`
- `SpinBox`
- `MeshViewer`
- `InOutFader`

**Suporte**
- `GUISkin` ✅ (temos o `Skin`)
- `GUIFont` ✅ (temos a `BitmapFont`)
- `GUIImageList` / `GUISpriteBank`
- `ModalScreen`

