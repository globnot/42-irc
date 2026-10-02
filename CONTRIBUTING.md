# Workflow Git — ft_irc

Ce document décrit comment on travaille à deux sur ce repo. Pas de dogme, juste les règles qu'on s'engage à suivre.

## Règle d'or

`main` doit **toujours compiler** et être dans un état stable. On ne push jamais dessus directement (c'est bloqué par la branch protection GitHub) : tout passe par une Pull Request.

## Configuration GitHub requise (fast-forward only)

Pour que la règle soit respectée même si quelqu'un clique sur le mauvais bouton par erreur, sur GitHub : **Settings → General → Pull Requests**

- Décoche **Allow merge commits**
- Décoche **Allow squash merging**
- Garde seulement **Allow rebase merging** cochée

Et dans **Settings → Branches → règle sur `main`** : coche **Require linear history** (bloque tout commit de merge qui tenterait quand même de passer).

Côté local, le repo est configuré avec `git config merge.ff only` (déjà fait) : un `git merge` qui ne serait pas un simple déplacement de pointeur échoue au lieu de créer un commit de merge.

## Nommage des branches

Format : `<type>/<sujet-court-en-kebab-case>`

| Type        | Usage                                              | Exemple                          |
|-------------|-----------------------------------------------------|-----------------------------------|
| `feature/`  | Nouvelle fonctionnalité                             | `feature/channel-mode`            |
| `fix/`      | Correction de bug                                   | `fix/poll-fd-leak`                |
| `refactor/` | Réorganisation sans changement de comportement      | `refactor/client-class`           |
| `docs/`     | Documentation uniquement                            | `docs/readme-resources`           |

On crée toujours la branche depuis `main` à jour (`git pull origin main` avant de partir).

## Commits

On suit la spec [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/) :

```
<type>[scope optionnel]: <description>
```

Types utilisés sur ce projet : `feat`, `fix`, `refactor`, `docs`, `test`, `chore`.

```
feat: add JOIN command handling
fix: prevent double-free on client disconnect
refactor: split Server::handleClient into smaller methods
feat(channel): add topic restriction to operators
```

Le scope entre parenthèses (ex: `(channel)`) est optionnel, à utiliser quand ça précise utilement quelle partie du code est touchée.

Pas de breaking change à gérer sur ce projet (pas de versioning sémantique/changelog auto), donc pas besoin de la notation `!`/`BREAKING CHANGE:` de la spec — on reste sur le sous-ensemble utile pour nous : des messages clairs et uniformes.

Un commit = un changement logique cohérent. **Important avec le workflow fast-forward only** (voir plus bas) : chaque commit individuel atterrit tel quel sur `main`, il n'y a pas de nettoyage automatique à la fin. Donc pas de commit "wip" ou "fix fix fix" qui traîne — on nettoie avec `git rebase -i` avant d'ouvrir/finaliser la PR (voir section Pull Requests).

## Pull Requests

1. Branche à jour avec `main` (`git fetch origin && git rebase origin/main`) avant d'ouvrir la PR.
2. **Nettoyer ses commits** avec `git rebase -i origin/main` : fusionner les "wip"/"fix typo", reformuler les messages. Avec le fast-forward only, ce qui est sur la branche atterrit tel quel sur `main` — pas de rattrapage automatique au moment du merge.
3. Titre clair, description courte : ce que ça fait, comment le tester si pertinent.
4. PR **petite et focalisée** : une fonctionnalité/un fix à la fois. Pas de PR de 2000 lignes qui touche 10 fichiers sans rapport.
5. **Une review obligatoire** de l'autre avant merge (configuré sur GitHub).
6. Merge en **fast-forward** (option "Rebase and merge" sur GitHub) : chaque commit individuel est rejoué par-dessus `main`, pas de commit de merge créé, historique linéaire ET détail des commits conservé.
7. Supprimer la branche après merge (bouton GitHub après le merge, ou `git branch -d`/`git push origin --delete`).

## Workflow complet (cheat-sheet)

```bash
# 1. Partir d'une main à jour
git checkout main
git pull origin main

# 2. Créer sa branche de feature
git checkout -b feature/mode-command

# 3. Travailler, committer au fil de l'avancement
git add <fichiers>
git commit -m "feat: add MODE command skeleton"
# ... autres commits ...

# 4. Si main a avancé pendant qu'on bosse (l'autre a mergé une PR)
git fetch origin
git rebase origin/main

# 5. Juste avant d'ouvrir la PR : nettoyer ses propres commits si besoin
git rebase -i origin/main   # squash les "wip", reformule les messages

# 6. Premier push de la branche
git push -u origin feature/mode-command
# push suivants (après un rebase, l'historique a changé) : git push --force-with-lease
```

Ensuite, sur GitHub (interface web, pas de commande puisque `main` est protégée) :

7. **Compare & pull request** → ouvrir la PR (titre clair + description courte).
8. L'autre review et approuve (ou demande des changements).
9. **Rebase and merge** → rejoue chaque commit par-dessus `main`, aucun commit de merge créé.
10. **Delete branch** (bouton qui apparaît juste après le merge).

Puis nettoyage en local :

```bash
git checkout main
git pull origin main                   # récupère le commit squashé
git branch -d feature/mode-command     # supprime la branche locale (safe, déjà mergée)
```

Et on recommence au point 1 pour la fonctionnalité suivante.

## Répartition des zones (à ajuster ensemble)

Pour éviter de se marcher dessus sur les mêmes fichiers :

- **Personne A** : _(ex: boucle réseau, `Server`, `poll()`, parsing bas niveau)_
- **Personne B** : _(ex: commandes IRC, `Channel`, `Client`, logique métier)_

Le fichier `Server.hpp`/`Client.hpp`/`Channel.hpp` (structures partagées) se discute à deux avant modif — c'est le fichier le plus susceptible de créer des conflits.

## En cas de conflit de merge

On ne résout jamais un conflit seul sur du code qu'on ne connaît pas : on s'appelle/se met autour de l'écran 5 minutes.
