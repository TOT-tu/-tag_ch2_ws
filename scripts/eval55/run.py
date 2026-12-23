import sys
from pathlib import Path
sys.path.insert(1,str(Path(__file__).resolve().parent.parent/'eval49'))
import batch
from contracts import require

if __name__=='__main__':
    require(sys.argv[1:] and sys.argv[1] in ("check","status","summary","plan","dry-run","run"),"MODE")
    if sys.argv[1]=='run':
        require(sys.argv[2:]==['--authorized'],'FULL_BATCH_ONLY')
        sys.argv.extend(['--block','V655_ALL'])
    batch.main()
