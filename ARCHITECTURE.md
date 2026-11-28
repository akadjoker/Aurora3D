# Aurora - arquitetura de render

Estado alvo. O que já existe está marcado; o resto é caminho.

---

## 1. A regra que decide tudo

Três coisas decidem um draw, e vêm de três donos diferentes. Misturá-las é a
origem de quase todos os problemas que apanhámos:

| entrada | exemplos | dono |
|---|---|---|
| **como a superfície é** | diffuse, emissive, metallic/roughness/ao, texturas, blend, cull | **Material** |
| **o que a malha tem** | bones, tangentes, UV1 | **Mesh** (o asset) |
| **em que condições se desenha** | ambiente, sol, sombras on/off, modo de render, pipeline | **Scene** |

Consequências, e são regras duras:

- Os **dados de superfície** nunca nomeiam um ficheiro `.vert/.frag` nem um
  uniform. Um material simples não sabe que shaders existem.
- Um material **pode** declarar techniques/passes explícitos quando quer ser
  desenhado de outra maneira — é a válvula de escape, e é opcional (§2.1).
- Um material **nunca** traz `ambient` — a luz ambiente é da cena, igual para
  toda a gente.
- Um material **pode** dizer *como quer ser desenhado* (ver §2). Não é a mesma
  coisa que escolher um ficheiro.

✅ feito: `program` e `ambient` fora dos materiais; `Scene` dona do ambiente.

---

## 2. Material → Technique → Pass

A hierarquia que já existe em Aurora, levada até ao fim (modelo do gameplay3d,
que é o que resolve a tua pergunta do "e se quero o Sinbad com outro shader"):

```
Material            "Sinbad/Body"
 └─ Technique       "default" | "lowQuality" | "wireframe"   <- escolhível em runtime
     └─ Pass        shaders + defines + estado
```

- **O Pass é que conhece shaders**, não o material: `vert`, `frag`, `defines`.
- **O programa é cacheado por `vert;frag;defines`**. É isto o sistema de
  variantes inteiro — sem registo de "kinds", sem permutador. Um define novo dá
  um programa novo automaticamente.
- **Os parâmetros herdam** Material → Technique → Pass. Pões `uDeepColor` uma
  vez no Material e todos os passes o veem. É isto que mata as 14 linhas de
  `setNamedConstant` do OceanDemo.
- **A technique escolhe-se por id em runtime**: `material->setTechnique("lowQuality")`.

**Resposta ao Sinbad com outro shader:** dás-lhe um material com outra
technique/pass. Nada global. O `setSurfaceProgram` que eu inventei era
exatamente o contrário disto e vai fora.

### 2.1 Concretamente: dar outro shader ao Sinbad

**Caso normal — 99% dos materiais.** Sem bloco de techniques: o motor usa a sua
technique padrão. É o que temos hoje.

```json
{ "name": "Sinbad/Body",
  "diffuse": [1, 1, 1],
  "texture_units": [ { "texture": "textures/sinbad_body.tga" } ] }
```

**Caso "quero outro shader".** O material declara techniques. Os dados de
superfície acima continuam iguais e continuam a herdar para todos os passes:

```json
{ "name": "Sinbad/Body",
  "diffuse": [1, 1, 1],
  "texture_units": [ { "texture": "textures/sinbad_body.tga" } ],

  "techniques": [
    { "name": "default" },
    { "name": "toon",
      "passes": [ { "vertex": "shaders/toon.vert",
                    "fragment": "shaders/toon.frag" } ] },
    { "name": "outline",
      "passes": [ { "vertex": "shaders/standard.vert",
                    "fragment": "shaders/standard.frag",
                    "defines": ["OUTLINE"], "cull": "anticlockwise" },
                  { "vertex": "shaders/standard.vert",
                    "fragment": "shaders/standard.frag" } ] }
  ] }
```

- `"default"` sem passes = a technique padrão do motor.
- `"outline"` tem **dois** passes — multi-pass já funciona hoje
  (`renderSubMesh` percorre todos os passes).
- `"defines"` muda a identidade do programa, logo compila/cacheia outro sem
  ficheiro novo.

**Trocar em runtime:**

```cpp
sinbadMat->setTechnique("toon");     // este material, em todo o lado
```

**Em código, sem JSON:**

```cpp
Material*  m = matMgr.create("Sinbad/Toon");
Technique* t = m->createTechnique("toon");
Pass*      p = t->createPass();
p->setProgram("shaders/toon.vert", "shaders/toon.frag");
p->setDefines("OUTLINE");
```

**Atenção — o material é partilhado.** `setTechnique()` afeta toda a gente que
use aquele material. Para variar por objeto há duas vias, ambas já existentes:

```cpp
renderer->setMaterial(i, outroMaterial);        // por submesh
Material* meu = matMgr.clone("Sinbad/Body", "Sinbad/Body#2");
```

O `MeshRenderer` liga material por submesh, portanto podes dar um shader
diferente só à espada e deixar o resto igual.

❌ por fazer: defines por Pass, cache por `vert;frag;defines`, herança de
parâmetros, technique por id, parser das techniques no JSON, apagar
`setSurfaceProgram`.

---

## 3. Como o contexto entra sem o material saber

Duas vias, ambas já a funcionar — e **é deliberado que o contexto não use
defines**: o mesmo programa serve skinned e estático, com e sem sombra.

**a) Uniforms de nome fixo**, escritos pelo `RenderSystem` em todos os draws:

```
uModel uView uProj uCameraPosition uTime
uAmbient uLightDir uSunColour
uUseSkinning        <- há palette de bones ligada?
uCsmNumCascades     <- há mapa de sombras ligado? (0 = não)
uUseColorTex uUseLightmapTex uUseCausticTex
uClipPlane uUnlit
```

**b) Auto-constants** (`ACT_TIME`, `ACT_WORLDVIEWPROJ_MATRIX`, ...) para o que
um pass queira pedir por nome.

> **Regra que não se quebra:** todo o uniform do contrato é escrito em **todos**
> os draws, incluindo o valor "desligado". Nunca dentro de um `if`. Cinco bugs
> num só dia vieram de assumir que "não escrito" significa zero — os uniforms
> guardam o valor anterior dentro do programa.

✅ feito, incluindo `AURORA_MAX_LIGHTS/BONES/CASCADES` injetados nos shaders a
partir do C++, para não poderem divergir.

---

## 4. O que o Scene possui

`main()` diz **o que a cena tem**, nunca **como se monta um frame**.

```cpp
scene.getSky().setProcedural();
scene.getShadows().enable(2048, 4);
scene.setSunHour(10.0f);
scene.setRenderMode(Scene::RM_UNLIT);
```

Frame, tudo dentro de `Scene::render()`, cada passo saltado se não for usado:

```
passe de sombras   (cascatas do sol + mapas de luzes locais)
passes de água     (reflexão/refração RTT)      <- por fazer
sky (drawFirst)
fila opaca
sky (drawLast)
fila transparente
```

✅ feito: sky, sombras do sol, modo de render, ordem do sky.
❌ por fazer: água como componente, sombras de luzes locais.

---

## 5. Luzes

- Tipos: point / directional / spot — os três implementados.
- Forward: até 8 luzes **por objeto** (`LightCuller` escolhe as melhores contra
  as bounds). O limite é por objeto, não por cena.
- Deferred: sem limite, um passe por luz. Continua suportado.
- **Sombras locais por slots**: 2 point (cubo de distância) + 2 spot
  (projetivo). Luz sem slot ilumina na mesma, só não projeta.
- A matemática de amostragem vive num include partilhado
  (`shadow_local.glsl`), usado pelo forward **e** pelo deferred — para não
  divergirem.

⚠️ meio feito: contrato e shaders ligados dos dois lados; falta o
`SceneShadows` desenhar os mapas.

---

## 6. Assets

- **Malha**: MCF v2.00 — geometria + **nomes** de slots de material.
- **Material companheiro**: `<malha>.materials.json`, carregado automaticamente
  e ligado por nome de slot.
- **Biblioteca partilhada**: `materials/*.materials.json`, carregada
  explicitamente; regista por nome, usa-se em qualquer lado
  (`getByName("Examples/Rockwall")`).
- O loader de malha guarda **tudo** o que o asset tem (todos os UV sets,
  tangentes, cor por vértice) — nunca deitar fora dados do asset.

✅ feito.

---

## 7. Decisão em aberto: o ciclo principal

Cada demo repete hoje ~60 linhas iguais: criar device, search paths, câmara com
free-fly, BatchRenderer para o HUD, o ciclo `update/clear/render/flip`, e o
shutdown. Nada disso é o que o demo *é*.

Uma classe base resolveria (`onStart`/`onUpdate`/`onDrawHud`), mas **é uma
decisão tua**: é a fronteira entre "motor" e "framework", e eu já a atravessei
uma vez sem perguntar. Fica aqui como decisão, não como plano.

---

## Ordem proposta

1. **Pass com defines + cache por `vert;frag;defines`** — é a base das
   variantes e não parte nada.
2. **Herança de parâmetros Material→Technique→Pass** — mata a configuração à
   mão nos mains (ocean, água).
3. **Technique por id** + apagar `setSurfaceProgram` — fecha o buraco do
   "Sinbad com outro shader".
4. **`SceneShadows` a desenhar os mapas locais** — fecha o que está a meio.
5. **Água como componente** — tira as 32 linhas de passes do FresnelDemo.
6. (7) só se decidires que sim.
