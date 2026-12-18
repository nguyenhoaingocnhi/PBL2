#!/usr/bin/env python3
"""Kiểm tra tĩnh các luồng giao diện và tài nguyên Qt của TutorFlow."""
from __future__ import annotations
from pathlib import Path
import re
import sys
import xml.etree.ElementTree as ET

sys.stdout.reconfigure(encoding='utf-8')
ROOT = Path(__file__).resolve().parents[1]
UI = ROOT / 'src/ui'
login = (UI / 'LoginWindow.cpp').read_text(encoding='utf-8')
stats = (UI / 'StatisticsView.cpp').read_text(encoding='utf-8')
main = (UI / 'MainWindow.cpp').read_text(encoding='utf-8')
contract = (UI / 'ContractPage.cpp').read_text(encoding='utf-8')
feedback = (UI / 'UiFeedback.h').read_text(encoding='utf-8')
management = (UI / 'ManagementUi.cpp').read_text(encoding='utf-8')
profile = (UI / 'ProfileEditor.h').read_text(encoding='utf-8')
schedule = (UI / 'ScheduleEditor.h').read_text(encoding='utf-8')

def check(condition: bool, description: str) -> None:
    if not condition:
        raise AssertionError(description)
    print(f'PASS | {description}')

def method(name: str) -> str:
    start = main.index(f'MainWindow::{name}(')
    return main[start:main.index('\n}', start)]

check(sorted(p.name for p in ROOT.glob('run*.bat')) == ['run_app.bat'] and
      'PBL2App.exe' in (ROOT / 'run_app.bat').read_text(encoding='utf-8'),
      'one Windows launcher opens the application')
check(login.count('addSlot(rememberCheck,') == 1 and 'hitButton(' in login and
      'setTabOrder(rememberCheck, login)' in login and 'new MainWindow(nullptr, username)' in login and
      login.index('validateAdminLogin(') < login.index('settings.setValue("login/username", username)') and
      'remove("login/username")' in login and 'settings.setValue("login/password"' not in login,
      'remembering an account saves only the successful login name and supports clearing it')

for role in ('Student', 'Tutor'):
    create = method(f'onAdd{role}')
    edit = method(f'onEdit{role}')
    check('ProfileEditor::add(' in create and 'FileManager::saveAll(' in create and
          'ProfileEditor::edit(' in edit and f'.update{role}(' in edit,
          f'{role} forms use the shared editor and persist through existing services')

check('FormCheck fc;' in profile and 'btnSave->setEnabled(false)' in profile and
      'btnSave->setEnabled(true)' in profile and 'records.pop_back()' in profile,
      'profile submission checks inputs, guards against repeated saves and rolls back on failure')
check(profile.count('new QLineEdit(') == 2 and 'streetAddress(' in profile and
      'setEditable(true)' not in profile and 'new QTextEdit' not in profile and
      all(field in profile for field in ('"profileName"', '"profilePhone"', '"hourlyAmount"',
                                         '"experience"', '"degree"', '"academicPerformance"')),
      'only name, phone and street address are free-text fields in profiles')
check(all(field in profile for field in ('"birthDay"', '"birthMonth"', '"birthYear"',
                                          'daysInMonth()', 'dobError(')),
      'birth date selectors respect calendar days and validate age on save')
check('new QCheckBox' in profile and 'ChoiceButton::Subjects' in profile and
      'ChoiceButton::Grades' in profile and 'selected.empty()' in profile and
      'grades->values().empty()' in profile and 'GradeUtils::valid(' in profile,
      'subjects and tutor grades are selected from checklists and required on save')
check('areaCombo(' in profile and 'ChoiceButton::Areas' in profile and
      all(setter in profile for setter in ('setAddress(', 'setArea(', 'setTeachingAreas(')),
      'both profile types store district selections separately from the street address')
check('Chọn quận, huyện Đà Nẵng' in profile and 'quận, huyện cũ' not in (main + profile).lower(),
      'student and tutor district pickers use the Đà Nẵng label')
check('STUDENT_FILTERS{"Tất cả", STUDENT_MATCHED, STUDENT_NEEDS_TUTOR}' in main and
      'TUTOR_FILTERS{"Tất cả", TUTOR_READY, TUTOR_UNAVAILABLE}' in main and
      'service.tutorBlockReason' in method('refreshAll') and
      'unmatchedSubjects' in method('updateMatchingStudentReqs') and
      all('fullyMatchedStudents' in method(fn) and 'receivingTutors()' in method(fn)
          for fn in ('refreshDashboardMetrics', 'refreshOverviewWidgets')) and
      'receivingTutors()' in method('refreshStatisticsMetrics') and 'student->getIsMatched()' in stats,
      'two states for each profile type, consistent filters, metrics and matching')
check('new ScheduleEditor(' in profile and 'scheduleInputError(' in profile and
      'QTimeEdit::timeChanged' in schedule and 'row.start->time() >= row.end->time()' in schedule and
      'apply->setEnabled(message.isEmpty() && (!restricted_ || selected > 0))' in schedule,
      'profile schedules use the shared picker with live range validation')

# The matching flow is the only way to create a class.
check('onAddClass' not in main and 'eligibleCandidates' in method('runSmartMatching') and
      'nearCandidates' not in main,
      'matching lists eligible tutors only and manual class creation is absent')
details = method('editClassDetails')
check('CLASS_FILTERS{"Tất cả", CLASS_OPEN, CLASS_COMPLETED}' in main and
      'status->addItems({CLASS_OPEN, CLASS_COMPLETED})' in details and
      'classStatusCombo->addItems(CLASS_FILTERS)' in main and
      all(old not in main + stats for old in ('Chờ xếp lịch', 'Đang học', 'Cần gia sư')) and
      'TutoringClass::OPEN' in stats and 'TutoringClass::COMPLETED' in stats and
      'openClassCount' in method('refreshClassSummary'),
      'classes have two consistent states in filters, forms and statistics')
check('{"Tất cả", "Có hiệu lực", "Đã hủy"}' in contract and
      'validityBadge(c.active)' in contract and 'contractPaymentFilter' in contract,
      'contract validity is independent of payment progress')
check('editClassDetails(' in method('acceptCandidateMatch') and
      'editClassDetails(' in method('onEditClass') and
      'service.create(candidate, error)' in details and 'service.update(' in details,
      'matched class creation and subsequent edits share one service-backed dialog')
check('save->setEnabled(false)' in details and 'save->setEnabled(true)' in details and
      'schedule->text().isEmpty()' in details and 'setCalendarPopup(true)' in details,
      'class editor checks schedule selection and guards against repeated saves')
check('ScheduleEditor' in details and 'restrictTo(' in details and
      'if (restricted_ && !window) continue;' in schedule and 'setTimeRange(' in schedule,
      'class schedules constrain day and time choices to common availability')
actions = method('classRowActions')
check(all('setClassRow(' in method(fn) for fn in ('populateClassTable', 'populateDashboardRecentTable'))
      and 'classRowActions(' in method('setClassRow')
      and all(name in actions for name in ('onEditClass(', 'openForClass(', 'onDeleteClass('))
      and '•••' not in method('populateDashboardRecentTable'),
      'overview and class list share edit, view, contract and delete actions')
check('openForClass(' in actions and
      'focusContract(c.id)' in contract and 'editContract(true, classId)' in contract,
      'class rows open the existing contract or preselect the matched class')
check('contractFees' in contract and 'paymentPreset' in contract and
      'hasReference("CLASS", id)' in contract,
      'contract form offers fee and payment choices and excludes contracted classes')

for control in ('createSearchPanel', 'statusTabs', 'styleTable', 'fitColumns', 'pager'):
    check(f'{control}(' in management and f'{control}(' in main and f'{control}(' in contract,
          f'{control} shared by management and contract pages')
check('UiFeedback::notify' in main and 'UiFeedback::notify' in contract and
      'setContractInputError' in contract,
      'nonmodal feedback and contract inline validation connected')
check('Qt::ElideRight' in management and 'setToolTip' in management,
      'tables elide long values and expose hover details')
default_no = re.compile(r'QMessageBox::Yes\s*\|\s*QMessageBox::No,\s*QMessageBox::No\)')
check(all(default_no.search(method(f'onDelete{role}')) for role in ('Student', 'Tutor', 'Class'))
      and len(default_no.findall(contract)) >= 2,
      'destructive operations default to No')
check('QTimer::singleShot(3500, toast,' in feedback and
      'Qt::WA_TransparentForMouseEvents' in feedback,
      'toast auto-hides and does not swallow mouse events')

# Validate that every Qt icon-resource alias resolves to real bytes.
qrc = ET.parse(ROOT / 'icons.qrc')
files = qrc.findall('.//file')
check(bool(files) and all((ROOT / f.text).is_file() and (ROOT / f.text).stat().st_size for f in files),
      f'all {len(files)} Qt resource files exist')
assets = {f.get('alias') for f in files}
icons = set()
for fn in (main, contract, management, profile, schedule, stats):
    icons.update(re.findall(r'setLucide\(\w+,\s*"([\w-]+)"', fn))
    icons.update(re.findall(r':/lucide/([\w-]+)\.png', fn))
for name in sorted(icons):
    check(name + '.png' in assets, f'icon available: {name}')
cmake = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
check(all(f'src/ui/{name}.cpp' in cmake for name in ('MainWindow', 'ManagementUi', 'ContractPage')),
      'Qt desktop target includes shared management controls')
print('RESULT | All static acceptance checks passed. QT EXECUTION NOT TESTED.')
