# Workflow Git — ft_irc

Ce document décrit comment on travaille à deux sur ce repo. Pas de dogme, juste les règles qu'on s'engage à suivre.

## Structure des branches

```
feature/xxx, fix/xxx, ...  →  PR  →  dev  →  (à chaque jalon)  →  PR  →  main
```

- **`main`** : toujours stable, toujours compilable. Reflète l'état "prêt pour la soutenance". On n'y merge que depuis `dev`, à des jalons choisis (pas à chaque petite feature).
- **`dev`** : branche d'intégration permanente. C'est elle qui avance au fil du travail quotidien — toutes les `feature/xxx`/`fix/xxx` visent `dev`, pas `main`.
- **`feature/xxx`, `fix/xxx`, ...** : branches de travail, créées depuis `dev`, courte durée de vie, supprimées après merge.

## Règle d'or

`main` et `dev` doivent **toujours compiler** et être dans un état stable. On ne push jamais dessus directement (bloqué par la branch protection GitHub) : tout passe par une Pull Request.

## Configuration GitHub requise (fast-forward only)

À appliquer à l'identique sur **`main`** ET sur **`dev`**.

Sur **Settings → General → Pull Requests** :

- Décoche **Allow merge commits**
- Décoche **Allow squash merging**
- Garde seulement **Allow rebase merging** cochée

Sur **Settings → Branches**, une règle de protection pour `main` ET une pour `dev` (même réglages pour les deux) :

- **Require a pull request before merging** (+ **Require approvals** = 1)
- **Require linear history**
- **Do not allow bypassing the above settings**

Côté local, le repo est configuré avec `git config merge.ff only` (déjà fait) : un `git merge` qui ne serait pas un simple déplacement de pointeur échoue au lieu de créer un commit de merge.

## Nommage des branches

Format : `<type>/<sujet-court-en-kebab-case>`

| Type        | Usage                                              | Exemple                          |
|-------------|-----------------------------------------------------|-----------------------------------|
| `feature/`  | Nouvelle fonctionnalité                             | `feature/channel-mode`            |
| `fix/`      | Correction de bug                                   | `fix/poll-fd-leak`                |
| `refactor/` | Réorganisation sans changement de comportement      | `refactor/client-class`           |
| `docs/`     | Documentation uniquement                            | `docs/readme-resources`           |

On crée toujours la branche depuis **`dev`** à jour (`git pull origin dev` avant de partir) — jamais depuis `main`.

## Commits

On suit la spec [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/) :

```
<type>[scope optionnel]: <description>
```

Types utilisés sur ce projet : `feat`, `fix`, `refactor`, `docs`, `test`, `chore` (tâches d'intendance qui ne changent ni le comportement du code ni la doc : `.gitignore`, Makefile, config d'outils...).

```
feat: add JOIN command handling
fix: prevent double-free on client disconnect
refactor: split Server::handleClient into smaller methods
feat(channel): add topic restriction to operators
```

Le scope entre parenthèses (ex: `(channel)`) est optionnel, à utiliser quand ça précise utilement quelle partie du code est touchée.

Pas de breaking change à gérer sur ce projet (pas de versioning sémantique/changelog auto), donc pas besoin de la notation `!`/`BREAKING CHANGE:` de la spec — on reste sur le sous-ensemble utile pour nous : des messages clairs et uniformes.

Un commit = un changement logique cohérent. **Important avec le workflow fast-forward only** : chaque commit individuel atterrit tel quel sur `dev` (puis `main`), il n'y a pas de nettoyage automatique à la fin. Donc pas de commit "wip" ou "fix fix fix" qui traîne — on nettoie avec `git rebase -i` avant d'ouvrir/finaliser la PR.

## Pull Requests (feature/fix → dev)

1. Branche à jour avec `dev` (`git fetch origin && git rebase origin/dev`) avant d'ouvrir la PR.
2. **Nettoyer ses commits** avec `git rebase -i origin/dev` : fusionner les "wip"/"fix typo", reformuler les messages.
3. Titre clair, description courte : ce que ça fait, comment le tester si pertinent.
4. PR **petite et focalisée** : une fonctionnalité/un fix à la fois. Pas de PR de 2000 lignes qui touche 10 fichiers sans rapport.
5. **Une review obligatoire** de l'autre avant merge (configuré sur GitHub).
6. Merge en **fast-forward** (option "Rebase and merge" sur GitHub) : chaque commit individuel est rejoué par-dessus `dev`, pas de commit de merge créé.
7. Supprimer la branche après merge (bouton GitHub après le merge, ou `git branch -d`/`git push origin --delete`).

## Workflow complet (cheat-sheet)

```bash
# 1. Partir d'un dev à jour
git checkout dev
git pull origin dev

# 2. Créer sa branche de feature
git checkout -b feature/mode-command

# 3. Travailler, committer au fil de l'avancement
git add <fichiers>
git commit -m "feat: add MODE command skeleton"
# ... autres commits ...

# 4. Si dev a avancé pendant qu'on bosse (l'autre a mergé une PR)
git fetch origin
git rebase origin/dev

# 5. Juste avant d'ouvrir la PR : nettoyer ses propres commits si besoin
git rebase -i origin/dev   # squash les "wip", reformule les messages

# 6. Premier push de la branche
git push -u origin feature/mode-command
# push suivants (après un rebase, l'historique a changé) : git push --force-with-lease
```

Ensuite, sur GitHub (interface web, pas de commande puisque `dev` est protégée) :

7. **Compare & pull request** → ouvrir la PR vers `dev` (titre clair + description courte).
8. L'autre review et approuve (ou demande des changements).
9. **Rebase and merge** → rejoue chaque commit par-dessus `dev`, aucun commit de merge créé.
10. **Delete branch** (bouton qui apparaît juste après le merge).

Puis nettoyage en local :

```bash
git checkout dev
git pull origin dev                    # récupère les nouveaux commits
git branch -d feature/mode-command     # supprime la branche locale (safe, déjà mergée)
```

Et on recommence au point 1 pour la fonctionnalité suivante.

## Mise à jour de main depuis dev (jalons)

`main` n'avance que par intermittence, quand `dev` est dans un état jugé stable/prêt (avant une soutenance, après avoir validé une série de features avec norminette + valgrind + tests réseau OK).

```bash
git checkout dev
git pull origin dev
```

Puis sur GitHub : ouvrir une PR **`dev` → `main`**, review, puis **Rebase and merge** (même logique que pour une feature). Pas de suppression de branche ici puisque `dev` est permanente.

En local ensuite :
```bash
git checkout main
git pull origin main
```

## Répartition des zones (à ajuster ensemble)

Pour éviter de se marcher dessus sur les mêmes fichiers :

- **Personne A** : _(ex: boucle réseau, `Server`, `poll()`, parsing bas niveau)_
- **Personne B** : _(ex: commandes IRC, `Channel`, `Client`, logique métier)_

Le fichier `Server.hpp`/`Client.hpp`/`Channel.hpp` (structures partagées) se discute à deux avant modif — c'est le fichier le plus susceptible de créer des conflits.

## Pourquoi un rebase peut créer un conflit

`dev` avance par PR successives. Pendant que tu travailles sur ta branche, l'autre peut merger la sienne — `dev` continue donc d'avancer sans toi.

Analogie : ta branche part d'un point précis de `dev`, comme une branche d'arbre qui part du tronc à une certaine hauteur. Le tronc continue de grandir pendant que tu développes la tienne. `git rebase origin/dev` coupe ta branche et la regreffe plus haut sur le tronc, en rejouant tes commits un par un par-dessus les nouveaux commits de `dev`.

Deux conséquences :

- Le **contenu** de tes commits ne change pas (sauf conflit, voir plus bas), mais leur **hash** change, puisque leur commit parent n'est plus le même. C'est pour ça qu'un push après rebase a besoin de `--force-with-lease` (jamais `--force` tout court, voir plus bas).
- Un **conflit** survient seulement si tes commits et ceux de `dev` ont touché **les mêmes lignes du même fichier**. Si l'autre a modifié un fichier que tu n'as jamais touché, le rebase se fait sans accroc.

### Résoudre un conflit de rebase

```bash
git fetch origin
git rebase origin/dev
```

Si Git s'arrête sur un conflit, il te le dit pour chaque fichier concerné (`CONFLICT (content): Merge conflict in ...`) et marque les zones en conflit directement dans le fichier avec `<<<<<<<`, `=======`, `>>>>>>>`.

**On ne résout jamais un conflit seul sur du code qu'on ne connaît pas** : on s'appelle/se met autour de l'écran 5 minutes, avec celui qui connaît le mieux la partie concernée.

Une fois le fichier corrigé à la main (en retirant les marqueurs `<<<<<<<`/`=======`/`>>>>>>>`) :

```bash
git add <fichier résolu>
git rebase --continue
```

Répète pour chaque commit en conflit, jusqu'à ce que `git rebase origin/dev` se termine sans erreur. Ensuite, pousse avec `git push --force-with-lease` (voir plus bas pourquoi pas `--force`).

Pour abandonner un rebase qui tourne mal et revenir à l'état d'avant :

```bash
git rebase --abort
```

## Pièges fréquents

### `--force` vs `--force-with-lease`

Après un rebase, ta branche locale et sa version déjà poussée sur `origin` divergent : un `git push` normal est refusé.

- `--force` écrase le distant sans vérifier. Si l'autre a poussé un commit sur la même branche entre-temps, ce commit disparaît sans prévenir.
- `--force-with-lease` vérifie d'abord que la branche distante est toujours là où tu l'as vue la dernière fois. Si quelqu'un a poussé entre-temps, le push est refusé plutôt que d'écraser son travail.

On utilise donc **toujours** `--force-with-lease`, jamais `--force` tout court.

### `git branch -d` refuse une branche pourtant mergée

Avec le merge en "Rebase and merge" (voir plus haut), GitHub ne reprend pas tes commits tels quels : il les **rejoue** sur `dev`, ce qui crée de nouveaux commits avec le même contenu mais un hash différent de ceux de ta branche locale.

Résultat : `git branch -d ma-branche` (minuscule) compare les hashs, pas le contenu. Il ne retrouve pas tes commits exacts dans l'historique de `dev` et refuse de supprimer la branche par précaution, même si elle est bien intégrée.

Pour vérifier que le contenu est réellement passé avant de forcer la suppression :

```bash
git diff ma-branche dev    # vide = aucune différence de contenu
git branch -D ma-branche   # majuscule = suppression forcée
```

`-D` après vérification manuelle est donc l'usage normal sur ce repo, pas une exception.

### `fetch`/`pull` avant de pousser : pas toujours nécessaire

- **Premier push d'une nouvelle branche** (`git push -u origin ma-branche`) : rien à récupérer avant, la branche n'existe pas encore côté distant.
- **Push suivant sur une branche que tu es seul à utiliser** : pas nécessaire non plus, sauf si tu viens de rebaser (alors `--force-with-lease`, voir plus haut).
- **Avant d'ouvrir une PR** : utile pour vérifier que `dev` n'a pas avancé entre-temps et, si besoin, rebaser dessus avant que l'autre ne review du code déjà dépassé.

## En cas de conflit de merge (résumé)

On ne résout jamais un conflit seul sur du code qu'on ne connaît pas : on s'appelle/se met autour de l'écran 5 minutes. Le détail de la procédure est plus haut (*Résoudre un conflit de rebase*).
