# bash completion for sopwin

_sopwin()
{
    local cur prev opts
    COMPREPLY=()
    cur="${COMP_WORDS[COMP_CWORD]}"
    prev="${COMP_WORDS[COMP_CWORD-1]}"
    opts="-s --suite -l --variant -o --origin -S --sop-dir -b --batch -t --title -i --show-ignored -E --hide-excluded -D --define -c --console -g --gui -C --chdir -v --verbose -q --quiet -h --help --version"
    cmds="open run sopdlg copydlg edit version"

    case "${prev}" in
        -S|--sop-dir|--sop|-C|--chdir)
            COMPREPLY=( $(compgen -d -- "${cur}") )
            return 0
            ;;
        -s|--suite)
            local suites=""
            if [ -d suite ]; then
                suites=$(ls -1 suite 2>/dev/null)
            elif [ -d /usr/share/soptools/suite ]; then
                suites=$(ls -1 /usr/share/soptools/suite 2>/dev/null)
            fi
            COMPREPLY=( $(compgen -W "${suites}" -- "${cur}") )
            return 0
            ;;
        -l|--variant)
            local variants="default simple zh_CN ja"
            local suite_root=""
            if [ -d suite/worldman ]; then
                suite_root=suite/worldman
            elif [ -d /usr/share/soptools/suite/worldman ]; then
                suite_root=/usr/share/soptools/suite/worldman
            fi
            if [ -n "$suite_root" ]; then
                variants=$(find "$suite_root" -mindepth 1 -maxdepth 1 -type d ! -name themes ! -name common -printf '%f\n' 2>/dev/null)
            fi
            COMPREPLY=( $(compgen -W "${variants}" -- "${cur}") )
            return 0
            ;;
        -o|--origin)
            COMPREPLY=( $(compgen -W "001 004 007 010 020 030 040 050 060 070 080 090 100 110 120 130 140 150" -- "${cur}") )
            return 0
            ;;
    esac

    if [[ ${cur} == -* ]]; then
        COMPREPLY=( $(compgen -W "${opts}" -- "${cur}") )
        return 0
    fi

    # Suggest CMD when first non-option argument
    local i
    local has_cmd=0
    for ((i=1; i < COMP_CWORD; i++)); do
        case "${COMP_WORDS[i]}" in
            open|run|sopdlg|copydlg|edit|version) has_cmd=1; break ;;
        esac
    done
    if [[ $has_cmd -eq 0 ]]; then
        COMPREPLY=( $(compgen -W "${cmds}" -- "${cur}") )
        if [[ ${#COMPREPLY[@]} -gt 0 ]]; then
            return 0
        fi
    fi

    COMPREPLY=( $(compgen -d -- "${cur}") )
}

complete -F _sopwin sopwin
