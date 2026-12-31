# cip.inc for kernel recipes that inherit kernel-yocto (for example NXP linux-imx).
# Required by linux-imx_%.bbappend. Applies only to MACHINE imx8mq-ecu150a1.
# The CIP folders are unpacked to UNPACKDIR (Yocto 5.1 styhead and later) or WORKDIR (older
# releases). The folder path below uses whichever one this Yocto release defines, so the same
# file works before and after a Yocto upgrade.
# Order: CIP folders are applied in do_patch:prepend, before kernel-yocto applies the SRC_URI patches,
# so the product patches in SRC_URI always come last.

require cip-series.inc

# Add whole folders: kernel-yocto passes every .patch in SRC_URI to scc on one
# command line, and tens of thousands of files hit "Argument list too long".
SRC_URI:append:imx8mq-ecu150a1 = " ${@' '.join('file://cip/%s/' % b for b in d.getVar('CIP_BATCHES').split())}"

do_patch:prepend:imx8mq-ecu150a1() {
    cd ${S}
    check_git_config
    # Disable automatic gc in the kernel source repo. Tens of thousands of CIP
    # commits leave many loose objects, and the plain "git am" that kgit-s2q
    # uses for the SRC_URI patches would then start a background gc, which
    # holds HEAD.lock while the next patch is being committed.
    git config gc.auto 0
    git config maintenance.auto false
    for batch in ${CIP_BATCHES}; do
        dir=${@d.getVar('UNPACKDIR') or d.getVar('WORKDIR')}/cip/$batch
        # --no-3way: accept only patches that apply as-is, regardless of am.threeWay
        # gc.auto=0: tens of thousands of commits trigger auto gc, which can lock HEAD and make git am fail
        # sort -V:   numeric order, so 10000-*.patch comes after 9999-*.patch, and local-*.patch comes last
        # user.name, user.email, --committer-date-is-author-date: the same commit IDs on every build
        #            and every machine (the -g<commit> part of uname -r depends on them). Not done with
        #            reproducible_git_committer_author, which only exists from Yocto 5.2 walnascar on.
        if ! ls $dir | grep '\.patch$' | sort -V | sed "s|^|$dir/|" \
            | xargs -d '\n' sh -c 'git -c gc.auto=0 -c user.name="${PATCH_GIT_USER_NAME}" -c user.email="${PATCH_GIT_USER_EMAIL}" am --no-3way --committer-date-is-author-date -q "$@" || exit 255' sh; then
            failed=$(git am --show-current-patch=raw 2>/dev/null | grep -m1 '^Subject:' || true)
            git am --abort || true
            bbfatal "CIP $batch: git am failed at: $failed"
        fi
    done
}
