#!/usr/bin/env python3
"""Static acceptance checks for TutorFlow UI Phase 2 (not a Qt runtime test)."""
from __future__ import annotations
from pathlib import Path
import re
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
main = (ROOT / 'src/ui/MainWindow.cpp').read_text(encoding='utf-8')
contract = (ROOT / 'src/ui/ContractPage.cpp').read_text(encoding='utf-8')
feedback = (ROOT / 'src/ui/UiFeedback.h').read_text(encoding='utf-8')

def check(condition: bool, description: str) -> None:
    if not condition:
        raise AssertionError(description)
    print(f'PASS | {description}')

# No accidental changes to core workflow definitions.
for operation in ('onAddStudent', 'onEditStudent', 'onDeleteStudent',
                  'onAddTutor', 'onEditTutor', 'onDeleteTutor',
                  'onAddClass', 'onEditClass', 'onDeleteClass'):
    check(f'void MainWindow::{operation}(' in main, f'{operation} entrypoint preserved')

for operation in ('onAddStudent', 'onEditStudent', 'onAddTutor',
                  'onEditTutor', 'onAddClass', 'onEditClass'):
    start = main.index(f'void MainWindow::{operation}(')
    next_start = main.find('\nvoid MainWindow::', start + 5)
    body = main[start:next_start if next_start >= 0 else None]
    check('FormCheck fc;' in body and 'btnSave->setEnabled(false)' in body and
          'btnSave->setEnabled(true)' in body,
          f'{operation} checks inputs and guards against repeated submission')

check('subjectInputError(v, QString::fromUtf8("Môn dạy"))' in main and
      'subjectInputError(v, QString::fromUtf8("Môn cần học"))' in main,
      'subject list live validations consistent with submit validations')
check(main.count('attachLive(txtSchedule, scheduleInputError);') == 6,
      'all 6 CRUD dialogs show live schedule validation')
check(main.count('fc.check(txtSchedule, scheduleInputError') >= 6,
      'all 6 CRUD dialogs check schedules on save')
check('UiFeedback::notify' in main and 'UiFeedback::notify' in contract and
      'setContractInputError' in contract,
      'nonmodal feedback and contract inline validation connected')
check('Qt::ElideRight' in main and 'Qt::ElideRight' in contract and
      'setToolTip' in main and 'setToolTip' in contract,
      'tables elide long values and expose hover details')
check('QMessageBox::Yes | QMessageBox::No, QMessageBox::No)' in main and
      'QMessageBox::Yes|QMessageBox::No,QMessageBox::No' in contract,
      'destructive operations default to No')
check('QTimer::singleShot(3500, toast,' in feedback and
      'Qt::WA_TransparentForMouseEvents' in feedback,
      'toast auto-hides and does not swallow mouse events')

# Validate that every Qt icon-resource alias resolves to real bytes.
qrc = ET.parse(ROOT / 'icons.qrc')
files = qrc.findall('.//file')
check(bool(files) and all((ROOT / f.text).is_file() for f in files),
      f'all {len(files)} Qt resource files exist')
assets = {f.get('alias') for f in files}
for fn in (main, contract):
    for name in re.findall(r'setLucide\(\w+,\s*"([\w-]+)"', fn):
        check(name + '.png' in assets, f'icon available: {name}')
check((ROOT / 'CMakeLists.txt').read_text().count('src/ui/MainWindow.cpp') >= 1,
      'Qt desktop target remains registered')
print('RESULT | All static acceptance checks passed. QT EXECUTION NOT TESTED.')
