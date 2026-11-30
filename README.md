# humno/installer

Builds Linux setups onto Ventoy sticks, plain sticks and disks, from a pinned catalog and a data repo you own.

## How it fits together

- `catalog/` is `humno/catalog`, pinned to one commit: how to install each app on each distro.
- `data/` is your data repo: the setups, your catalog entries, tags and dotfiles. It starts as
  `humno/data-template`; `humno data use owner/repo` points it at yours.
- `humno` is the manager, for Windows, Linux and macOS. `humno-engine` runs on the target.

## Commands

    humno setups                list the setups in data/setups
    humno setup show <name>     a setup with everything it inherits, resolved against the catalog
    humno validate              check the catalog and every setup
    humno data use owner/repo   point data/ at another data repo
    humno catalog update        move the catalog pin to the newest catalog commit
    humno hooks run <stage> <name> [--personal PERSONAL]
                                  run the setup's hooks of one stage, in order
    humno hooks install-firstboot <name> --target ROOT [--personal PERSONAL]
                                  make the installed system at ROOT run the firstboot hooks once

Clone with `git clone --recursive`, or run `git submodule update --init` after cloning.

## Hooks

A setup lists shell scripts from its data repo by stage (`build`, `install`, `firstboot`,
`session`):

    [[hooks]]
    stage  = "firstboot"
    script = "hooks/storage-join.sh"

A setup's hooks run after those of the setup it `extends`, in the order written; the same hook
listed twice runs once. A stage stops at the first script that fails and exits with its code.
Each script runs with `sh` and gets `HUMNO_SETUP` (the resolved setup as JSON), `HUMNO_DATA`
(the data repo), `HUMNO_PERSONAL` (the stick's `personal/` folder) and `HUMNO_STAGE`.
After a disk install the resolved setup also carries what the review screen chose, under
`choices`: `choices.storage` is `{"node": "data-disk" | "folder" | "none", "path", "threshold",
"join"}`, with `path` only for a node and `join` false without one.

`firstboot` hooks run as root after `network-online.target`, from `humno-firstboot.service`
in the installed system: it removes itself once every hook succeeded and runs all of them again
on the next boot after a failure, so a firstboot hook must be safe to run twice. Its log is
`/var/log/humno/firstboot.log` and `journalctl -u humno-firstboot`. The engine offers the
same as `humno-engine hooks run` and `humno-engine hooks install-firstboot`, working from a
resolved setup instead of the data repo's setups.
