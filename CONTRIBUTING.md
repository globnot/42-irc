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

## En cas de conflit de merge

On ne résout jamais un conflit seul sur du code qu'on ne connaît pas : on s'appelle/se met autour de l'écran 5 minutes.
