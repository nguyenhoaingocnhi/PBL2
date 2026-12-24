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
app = (ROOT / 'src/main.cpp').read_text(encoding='utf-8')
login = (UI / 'LoginWindow.cpp').read_text(encoding='utf-8')
stats = (UI / 'StatisticsView.cpp').read_text(encoding='utf-8')
main = (UI / 'MainWindow.cpp').read_text(encoding='utf-8')
dialogs = (UI / 'AdminDialogs.cpp').read_text(encoding='utf-8')
contract = (UI / 'ContractPage.cpp').read_text(encoding='utf-8')
contract_header = (UI / 'ContractPage.h').read_text(encoding='utf-8')
feedback = (UI / 'UiFeedback.h').read_text(encoding='utf-8')
management = (UI / 'ManagementUi.cpp').read_text(encoding='utf-8')
management_header = (UI / 'ManagementUi.h').read_text(encoding='utf-8')
profile = (UI / 'ProfileEditor.h').read_text(encoding='utf-8')
profile_details = (UI / 'ProfileDetails.h').read_text(encoding='utf-8')
schedule = (UI / 'ScheduleEditor.h').read_text(encoding='utf-8')
schedule_rules = (ROOT / 'src/utils/ScheduleUtils.h').read_text(encoding='utf-8')

def check(condition: bool, description: str) -> None:
    if not condition:
        raise AssertionError(description)
    print(f'PASS | {description}')

def body(source: str, name: str) -> str:
    start = source.index(f'{name}(')
    return source[start:source.index('\n}', start)]

def method(name: str) -> str:
    return body(main, f'MainWindow::{name}')

check(sorted(p.name for p in ROOT.glob('run*.bat')) == ['run_app.bat'] and
      'PBL2App.exe' in (ROOT / 'run_app.bat').read_text(encoding='utf-8'),
      'one Windows launcher opens the application')
check(login.count('addSlot(rememberCheck,') == 1 and 'hitButton(' in login and
      'setTabOrder(rememberCheck, login)' in login and 'new MainWindow(nullptr, username)' in login and
      login.index('validateAdminLogin(') < login.index('settings.setValue("login/username", username)') and
      'remove("login/username")' in login and 'settings.setValue("login/password"' not in login,
      'remembering an account saves only the successful login name and supports clearing it')

# Chỉ xét vùng tiêu đề để vẫn cho phép hướng dẫn trong biểu mẫu và bảng kết quả.
for page, end, title, action in (
        (method('createStudentPage'), 'addWidget(topCard)', 'Quản lý học sinh', 'btnAddStudent'),
        (method('createTutorPage'), 'addWidget(topCard)', 'Quản lý gia sư', 'btnAddTutor'),
        (method('createMatchingPage'), 'addLayout(heading)', 'Tìm gia sư', 'findTutorButton'),
        (method('createClassPage'), 'addWidget(topCard)', 'Quản lý lớp học', 'searchTutors'),
        (body(contract, 'ContractPage::ContractPage'), 'addWidget(banner)', 'Quản lý hợp đồng', None),
        (body(stats, 'StatisticsView::StatisticsView'), 'addWidget(banner)', 'Thống kê', 'reload')):
    heading = page[:page.index(end)]
    check('pageIcon(' in heading and f'label("{title}"' in heading
          and heading.count('label(') == 1 and 'new QLabel' not in heading
          and (not action or f'addWidget({action})' in heading),
          f'{title} keeps its title, icon and actions without an extra description')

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
check("dob->yearSelector()" in profile and "&QComboBox::currentIndexChanged, grade" in profile
      and "level >= 1 && level <= 12" in profile and "grade->setCurrentIndex(" in profile
      and "usualBirthYear" not in profile and "grade->setEnabled(false)" not in profile
      and "draft.setGrade(grade->currentText().toStdString())" in profile,
      'birth year suggests a school grade and the chosen grade is saved independently')
check('new QCheckBox' in profile and 'ChoiceButton::Subjects' in profile and
      'ChoiceButton::Grades' in profile and 'selected.empty()' in profile and
      'grades->values().empty()' in profile and 'GradeUtils::valid(' in profile,
      'subjects and tutor grades are selected from checklists and required on save')
check('areaCombo(' in profile and 'ChoiceButton::Areas' in profile and
      all(setter in profile for setter in ('setAddress(', 'setArea(', 'setTeachingAreas(')),
      'both profile types store district selections separately from the street address')
check('Chọn quận, huyện Đà Nẵng' in profile and 'quận, huyện cũ' not in (main + profile).lower(),
      'student and tutor district pickers use the Đà Nẵng label')
status_labels = {
    'STUDENT_MATCHED': 'Đã ghép đủ', 'STUDENT_NEEDS_TUTOR': 'Cần ghép', 'STUDENT_LOCKED': 'Đã khóa',
    'TUTOR_READY': 'Sẵn sàng', 'TUTOR_LOCKED': 'Đã khóa', 'TUTOR_UNAVAILABLE': 'Chưa sẵn sàng',
    'CLASS_LOCKED': 'Đã khóa', 'CONTRACT_ACTIVE': 'Có hiệu lực', 'CONTRACT_CANCELLED': 'Đã hủy',
}
check(all(f'{name} = "{label}"' in management_header for name, label in status_labels.items())
      and all(name in (contract if name.startswith('CONTRACT_') else main) for name in status_labels),
      'management pages share the student, tutor, class and contract status labels')
check(all(token in main for token in ('STUDENT_MATCHED', 'STUDENT_NEEDS_TUTOR',
                                     'STUDENT_LOCKED', 'STUDENT_NO_SCHEDULE')) and
      re.search(r'TUTOR_FILTERS\{\s*"Tất cả", TUTOR_READY, TUTOR_LOCKED, TUTOR_UNAVAILABLE\s*\}', main) and
      'service.tutorBlockReason' in method('refreshAll') and
      'unmatchedSubjects' in method('updateMatchingStudentReqs') and
      all('fullyMatchedStudents' in method(fn) and 'receivingTutors()' in method(fn)
          for fn in ('refreshDashboardMetrics', 'refreshOverviewWidgets')) and
      'receivingTutors()' in method('refreshStatisticsMetrics') and 'state == ClassService::StudentState::Matched' in stats,
      'student and tutor filters distinguish manual locks and unavailable tutors while counts track actual availability')
student_rows = method('populateStudentTable')
tutor_rows = method('populateTutorTable')
refresh = method('refreshAll')
check('#include "ProfileDetails.h"' in main and 'class ProfileDetails final : public QDialog' in profile_details
      and all(token in profile_details for token in ('"studentDetails"', '"tutorDetails"', '"closeProfileDetails"',
              'new QScrollArea', 'Qt::PlainText', 'Qt::TextSelectableByMouse', 'setWordWrap(true)',
              'Thông tin cá nhân', 'Thông tin học tập', 'Thông tin giảng dạy', 'Lớp đang học', 'Lớp đang dạy')),
      'profile details present selectable, wrapped text and current classes in scrollable dialogs')
for role, rows in [('Student', student_rows), ('Tutor', tutor_rows)]:
    view = method(f'onView{role}')
    classes = 'getEnrolledClasses()' if role == 'Student' else 'getTeachingClasses()'
    check(f'onView{role}(' in rows and 'connect(btnView,' in rows
          and 'ProfileDetails ' in view and '.exec()' in view and 'QMessageBox::information' not in view
          and classes in view and '.addClass(' in view and 'classSubjects(*lesson)' in view
          and 'scheduleSummary(lesson->getSchedule())' in view,
          f'{role} view action opens a dedicated dialog with subjects and schedules for current classes')
check('studentFreeSlots(*s)' in method('onViewStudent')
      and 'tutorFreeSlots(*t)' in method('onViewTutor')
      and 'assignmentService.tutorFreeSlots(*t)' in tutor_rows
      and 'assignmentService.studentFreeSlots(*s)' in student_rows,
      'student and tutor schedule displays exclude currently booked lesson times')
student_edit = method('onEditStudent')
check(all(token not in profile for token in ('studentLocked', 'Khóa ghép lớp mới',
                                             'Các lớp đang học vẫn được giữ nguyên'))
      and 'Student proposed = *s;' in student_edit
      and 'ProfileEditor::edit(this, proposed, true, students' in student_edit
      and '.updateStudent(*s, proposed, error)' in student_edit
      and 'setIsLocked(' not in profile + student_edit,
      'student forms omit the lock checkbox and reminder and preserve the saved lock on edit')
check('const bool locking = !s->getIsLocked();' in student_rows
      and '.setStudentLocked(*s, locking, error)' in student_rows
      and 'state == StudentState::Locked' in student_rows
      and 'static_cast<int>(state) != statusFilter' in student_rows
      and all('STUDENT_FILTERS.at(' in view and 'studentStates.value(s)' in view
              for view in (student_rows, method('onViewStudent'))),
      'student lock is controlled from the table and shown in filters and details')
check('student->getIsLocked() || student->getIsMatched()' in refresh
      and 'case StudentState::Locked: ++lockedStudents' in refresh
      and 'case StudentState::Matched: ++fullyMatchedStudents' in refresh
      and 'totalS - matched - lockedStudents - studentsWithoutSchedule' in method('refreshOverviewWidgets')
      and 'totalS - lockedStudents' in method('refreshDashboardMetrics')
      and 'case StudentState::NoSchedule: ++studentsWithoutSchedule' in refresh
      and 'service.studentState(*student)' in refresh
      and 'participating - matched - studentsWithoutSchedule' in method('refreshDashboardMetrics')
      and 'assignments.studentState(*student)' in stats
      and 'if (state == ClassService::StudentState::Locked) continue;' in stats,
      'locked students are counted separately and excluded from matching and demand statistics')
tutor_edit = re.search(r'if \(editing\)\s*\{\s*tutorLocked = new QCheckBox\(.*?\n\s*\}', profile, re.S)
check(tutor_edit and profile.count('new QCheckBox("Khóa nhận lớp mới"') == 1
      and 'left->addRow(tutorLocked)' in tutor_edit.group()
      and 'Các lớp đang dạy vẫn được giữ nguyên.' not in profile.replace(tutor_edit.group(), ''),
      'adding a tutor omits both the lock checkbox and its reminder')
check('tutorLocked->setChecked(!draft.getIsAvailable())' in tutor_edit.group()
      and 'if (tutorLocked)' in profile
      and 'draft.setIsAvailable(canAcceptClasses)' in profile
      and 'canAcceptClasses = !tutorLocked || !tutorLocked->isChecked()' in profile
      and 'if (canAcceptClasses &&' in profile
      and 'amount->text().toLongLong() > 0' in profile
      and 'schedule->text().isEmpty() ? "Chọn ngày và giờ rảnh để nhận lớp."' in profile
      and 'tutorStatus"' not in profile and 'if (!tutor.getIsAvailable()) return Locked;' in main
      and '.setTutorLocked(*t, locking, error)' in tutor_rows,
      'new tutors require availability and existing tutors can be locked in the editor or the table')
lock_button = body(management, 'profileLockButton')
check('QIcon lockActionIcon(' in management and 'lockButton = new QPushButton(parent)' in lock_button
      and 'lockButton->setText(' not in lock_button
      and 'locked ? "Mở khóa" : "Khóa"' in lock_button
      and 'lockButton->setIcon(lockActionIcon(locked, color))' in lock_button
      and 'UiFeedback::describeAction(lockButton,' in lock_button,
      'the shared lock button has an accessible action name and a state-specific icon')
for role, rows in [('Student', student_rows), ('Tutor', tutor_rows)]:
    check(f'profileLockButton(actW, locked, "toggle{role}Availability"' in rows
          and 'actL->addWidget(lockButton)' in rows and 'connect(lockButton,' in rows
          and f'.set{role}Locked(' in rows and 'refreshAll()' in rows,
          f'{role} table uses the shared lock button, persists the change and refreshes the views')
check('setTabCounts(tutorTabs, {totalT, avail, lockedTutors, unavailable});' in main
      and 'total - avail - lockedTutors' in method('refreshTutorSummary')
      and 'totalT - avail - lockedTutors' in method('refreshDashboardMetrics')
      and 'TUTOR_FILTERS[' not in main and 'tutorStateLabel(state)' in tutor_rows
      and '"LÝ DO"' in method('createTutorPage')
      and 'setColumnAvailable(9, hasBlocked)' in tutor_rows and 'unavailableColumns.contains(column)' in management
      and 'onDeleteTutor' not in main and '"trash-2"' not in tutor_rows
      and re.findall(r'actL->addWidget\((\w+)\)', tutor_rows) == ['btnView', 'btnEdit', 'lockButton'],
      'tutors have four filters, conditional reason column, and icon actions for viewing, editing and locking or unlocking')
check('studentFindTutor' in student_rows and 'btnDel' not in student_rows
      and all(token not in main for token in ('onDeleteStudent', '.removeStudent(', '.removeTutor('))
      and '"trash-2"' not in student_rows,
      'student rows retain matching and profile actions without a delete action')
check('new ScheduleEditor(' in profile and 'scheduleInputError(' in profile and
      'QTimeEdit::timeChanged' in schedule and 'row.start->time() >= row.end->time()' in schedule and
      'apply->setEnabled(message.isEmpty() && (!restricted_ || selected > 0))' in schedule and
      'editAvailabilitySchedule()' in schedule and 'validAvailability(joined.toStdString())' in schedule,
      'profile schedules use the shared picker with live range validation')
check('minimumAvailabilityWindows(selected)' in profile and 'if (!editing' in profile
      and 'parseWindows(schedule->text().toStdString())' in profile
      and 'ScheduleUtils::freeSlots(windows, {}).size()' in profile and 'usable < minimumWindows' in profile
      and '2 khung/môn' in profile,
      'new students require two schedule windows per distinct subject')
check('service.studentFreeSlots(*s)' in method('updateMatchingStudentReqs')
      and 'Đã trừ lịch các lớp đang học' in method('updateMatchingStudentReqs')
      and 'Giờ rảnh còn lại' in main,
      'matching request summary excludes the student’s already-booked class times')

# The matching flow is the only way to create a class.
check('onAddClass' not in main and 'eligibleCandidates' in method('runSmartMatching') and
      'nearCandidates' not in main,
      'matching lists eligible tutors only and manual class creation is absent')
details = method('editClassDetails')
summary = method('refreshClassSummary')
class_page = method('createClassPage')
class_rows = method('populateClassTable')
check('CLASS_FILTERS{"Tất cả", CLASS_OPEN, CLASS_LOCKED}' in main
      and 'classTabs = statusTabs(tabRow, classStatusCombo, CLASS_FILTERS)' in class_page
      and 'connect(classStatusCombo, &QComboBox::currentIndexChanged' in class_page
      and 'jumpToRow(classTable, 0)' in class_page
      and 'classStatusCombo->setCurrentIndex(0)' in method('resetClassFilters')
      and 'setTabCounts(classTabs, {total, openClassCount, locked});' in summary,
      'class tabs show All, Open and Locked counts and clearing the filters returns to All')
check('statusFilter = classStatusCombo->currentText()' in class_rows
      and 'locked = lockedClasses.count(c->getClassID()) != 0' in class_rows
      and 'if (statusFilter == CLASS_OPEN && locked) continue;' in class_rows
      and 'if (statusFilter == CLASS_LOCKED && !locked) continue;' in class_rows,
      'open and locked tabs show complementary groups of classes')
check('status = label(locked ? CLASS_LOCKED : CLASS_OPEN' in details and
      'status->setObjectName("classStatus")' in details and 'candidate.setStatus(' not in details and
      'status = new QComboBox' not in details and
      all(old not in main + stats for old in ('Chờ xếp lịch', 'Đang học', 'Cần gia sư',
                                               'Hoàn thành', 'CLASS_COMPLETED', 'classSumCompleted')),
      'class status is read-only and can only be changed with the lock action')
check('"Tổng lớp"' in main and 'CLASS_LOCKED' in class_page
      and all(f'classSum{name}->setText(' in summary for name in ('Total', 'Active', 'Locked'))
      and 'lockedClasses.size()' in summary and 'openClassCount = static_cast<int>(classes.size())' in summary
      and 'total = openClassCount + locked' in summary and 'FileManager::lockedClasses()' in refresh,
      'total classes equal all open and locked classes combined')
check('{"Tất cả", CONTRACT_ACTIVE, CONTRACT_CANCELLED}' in contract and
      'validityBadge(c.active)' in contract and 'contractPaymentFilter' in contract,
      'contract validity is independent of payment progress')

# Thứ tự nhãn trong chú giải phải trùng với thứ tự số lượng truyền cho từng biểu đồ.
charts = body(stats, 'StatisticsView::StatisticsView')
totals = body(stats, 'StatisticsView::refresh')
check('statsUpdatedAt' not in stats and 'Cập nhật lúc' not in stats
      and 'QDate::currentDate()' in totals and '&StatisticsView::refreshRequested' in charts
      and '&StatisticsView::refreshRequested, this, &MainWindow::refreshAll' in main,
      'statistics keep the refresh button without a timestamp')
check(all('refreshAll()' in method(fn) for fn in ('onAddStudent', 'onEditStudent', 'onAddTutor',
          'onEditTutor', 'acceptCandidateMatch', 'onEditClass'))
      and refresh.index('contractPage->refresh()') < refresh.index('refreshStatisticsMetrics()'),
      'profile and class changes refresh the contract ledger before recalculating statistics')
date_check = main[main.index('auto refreshDate ='):main.index('connect(clock,')]
check('now.msecsTo(today.addDays(1).startOfDay())' in date_check and 'clock->start(untilMidnight' in date_check
      and 'if (displayedDate == today) return;' in date_check and 'if (dayChanged) refreshStatisticsMetrics()' in date_check
      and 'GradeUtils::schoolYear(today.year(), today.month())' in date_check
      and 's->getGradeYear() < year' in date_check and 'pending && QApplication::activeModalWidget()' in date_check
      and date_check.index('if (pending)') < date_check.index('advanceSchoolYear(year, error)') < date_check.index('refreshAll()')
      and all(token not in date_check for token in ('contractPage->refresh()', 'FileManager::'))
      and '&QTimer::timeout, this, refreshDate' in main and '&QGuiApplication::applicationStateChanged' in main
      and 'if (state == Qt::ApplicationActive) refreshDate();' in main,
      'midnight and foreground date checks refresh statistics on a day change without polling files')
for group, title, states, counts in (
        ('students', 'Học sinh', ['STUDENT_MATCHED', 'STUDENT_NEEDS_TUTOR',
                                  'STUDENT_NO_SCHEDULE', 'STUDENT_LOCKED'],
         'matched, unmatched, noSchedule, lockedStudents'),
        ('tutors', 'Gia sư', ['TUTOR_READY', 'TUTOR_LOCKED', 'TUTOR_UNAVAILABLE'],
         'receivingTutors, lockedTutors, unavailable'),
        ('classes', 'Lớp học', ['TutoringClass::OPEN', 'CLASS_LOCKED'], 'open, lockedClassCount'),
        ('contracts', 'Hợp đồng', ['CONTRACT_ACTIVE', 'CONTRACT_CANCELLED'],
         'active, contractPage->contractCount() - active')):
    start = charts.index(f'{group}_ = new StateCard("{title}"')
    legend = charts[start:charts.index('});', start)]
    check(re.findall(r'\{([\w:]+),', legend) == states
          and f'{group}_->setCounts({{{counts}}})' in totals,
          f'{title} chart aligns management status labels with the corresponding counts')
check('accumulate(counts.begin(), counts.end(), 0)' in stats and 'ring_->setCounts(counts, total)' in stats
      and '100LL * counts[i] / total' in stats and 'max_element(remainders.begin(), remainders.end())' in stats,
      'ring totals include every state and rounded percentages account for the remaining points')
check('students.size()) - studentCount' in totals
      and totals.index('++grades[grade - 1]') < totals.index('if (state == ClassService::StudentState::Locked) continue;')
      < totals.index('++studentCount') < totals.index('subjects.count(student->getNeedSubjects()')
      and '100.0 * matched / studentCount' in totals,
      'student rings and grade counts include locked profiles while demand and match rate exclude them')
check('if (!tutor->getIsAvailable()) ++lockedTutors;' in totals
      and 'tutors.size()) - receivingTutors - lockedTutors' in totals
      and re.search(r'\{TUTOR_UNAVAILABLE,\s*[^,}]+,\s*true\}', charts)
      and 'row.line->setVisible(!row.hideWhenEmpty || counts[i] > 0)' in stats,
      'unavailable tutors are unlocked, counted separately and hidden from the legend when absent')
check('lockedClasses.size()' in method('refreshStatisticsMetrics')
      and 'open = static_cast<int>(classes.size())' in totals
      and 'for (auto* item : classes)' in totals and 'start >= first && start <= today' in totals
      and 'contractPage->activeContractCount()' in totals and 'contractPage->monthlyRevenue(' in totals,
      'class rings include locked classes while monthly starts and payments keep their date rules')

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
check('kMinLessonMinutes = 60' in schedule_rules and 'ScheduleUtils::kMinLessonMinutes' in schedule
      and 'ScheduleUtils::validLessonDurations(row.value(), original_)' in schedule
      and 'ScheduleUtils::parseWindows(' in schedule and 'row.picker->setCurrentIndex(selectedRange)' in schedule
      and 'containsLesson(option, *current)' in schedule and 'ranges.append(*current)' in schedule,
      'the picker offers multiple windows per day and preserves unchanged short lessons')
accept = method('acceptCandidateMatch')
check('ScheduleEditor::suggestLesson(' in accept and 'ScheduleEditor::firstLesson(' in accept
      and 'day < first' in accept and 'dayKey(now.date())' in schedule
      and 'service.canChangeStartDate(candidate)' in details and 'date->setEnabled(canSetStart)' in details
      and 'ScheduleEditor::firstLesson(' in details and 'candidate.setStartDate(' in details,
      'the class form previews the earliest lesson and respects the service rule for changing dates')
check('matchesSearch(toQ(c->getSchedule()), scheduleFilter)' in class_rows
      and 'matchesSearch(scheduleSummary(c->getSchedule()), scheduleFilter)' in class_rows,
      'class search accepts the stored schedule and its displayed summary')
extras = body(main, 'extraSubjectsForClass')
check('!creating && !locked' in details and 'extraSubjectsForClass(' in details
      and 'applyExtraSubjects(candidate, originalSubject, extras)' in details
      and 'student.getIsLocked()' in extras and '!tutor.getIsAvailable()' in extras
      and 'tutor.teachesGrade(' in extras and 'service.unmatchedSubjects(' in extras
      and 'SubjectUtils::contains(' in extras,
      'open classes offer additional unmatched subjects supported by the current tutor')
actions = method('classRowActions')
check(all('setClassRow(' in method(fn) for fn in ('populateClassTable', 'populateDashboardRecentTable'))
      and 'classRowActions(item, locked)' in method('setClassRow')
      and all(name in actions for name in ('"classEdit"', '"classContract"', 'onEditClass(', 'openForClass(',
              'profileLockButton(actions, locked, "toggleClassLock"', 'toggleClassLock(id)'))
      and all(old not in main for old in ('classDelete', 'onDeleteClass'))
      and '•••' not in method('populateDashboardRecentTable'),
      'overview and class list share edit or view, contract and lock or unlock actions')
check('classBadge(locked)' in method('setClassRow')
      and 'if (locked) return pillBadge(CLASS_LOCKED' in body(main, 'classBadge')
      and 'locked ? "eye" : "pencil"' in actions
      and re.search(r'if \(locked\)\s*\{\s*schedule->setDisabled\(true\)', details)
      and re.search(r'if \(!locked\)\s*\{\s*auto\* save = button\(', details)
      and 'Lịch trước khi khóa' in details and 'Trước khi khóa' not in details,
      'locked classes show their saved schedule in a read-only dialog')
check(all('classesByDescendingId(classes, lockedClasses)' in method(fn)
          for fn in ('populateClassTable', 'populateDashboardRecentTable'))
      and 'ordered.append(&entry.second)' in body(main, 'classesByDescendingId')
      and 'getUpdatedAt' not in method('populateDashboardRecentTable')
      and 'number(a) > number(b)' in main and 'min(5,' in method('populateDashboardRecentTable'),
      'dashboard and full list include locked classes in descending numeric order regardless of update time')
check('textCell(3, classGrade(item)' in method('setClassRow')
      and 'textCell(4, classSubjects(item)' in method('setClassRow')
      and 'textCell(1,' in method('setClassRow') and 'RecentStudentCell' not in main
      and 'new ProfileNameCell(toQ(s->getFullName()), toQ(s->getPhone()))' in method('populateStudentTable'),
      'class rows separate grade and subject and student names are shown without initial circles')
check('studentTable->setCellWidget(row, 3, profileText(subjects, BLUE, true))' in method('populateStudentTable')
      and 'state == StudentState::NeedsTutor || state == StudentState::NoSchedule' in method('populateStudentTable')
      and 'joinStrings(remaining)' in method('populateStudentTable')
      and 'matchesSearch(subjects, subjectFilter)' in method('populateStudentTable')
      and 'tutorTable->setCellWidget(row, 3, profileText(joinStrings(' in method('populateTutorTable'),
      'students needing tutors display and filter only unmatched subjects')
toggle = method('toggleClassLock')
check('lockedClasses.count(id)' in toggle
      and 'unlocking ? service.unlockClass(id, error) : service.lockClass(id, error)' in toggle
      and toggle.index('if (!saved)') < toggle.index('return;', toggle.index('if (!saved)')) < toggle.index('refreshAll()')
      and 'contractPage->refresh()' in refresh and 'refreshStatisticsMetrics()' in refresh,
      'a single service call toggles the class and contract and refreshes views only on success')
check('confirmClassUnlock' not in main and 'ClassUnlockOptions' not in main
      and 'QMessageBox::question(' in toggle
      and 'QMessageBox::Yes | QMessageBox::No' in toggle
      and 'QMessageBox::No) != QMessageBox::Yes) return;' in toggle
      and 'QMessageBox::question(' in student_rows
      and 'QMessageBox::question(' in tutor_rows
      and all(token not in toggle for token in ('availableSlots(', 'canKeepSchedule(', 'unlockTutor', 'validateExisting(')),
      'locking and unlocking confirm impact and keep locked profiles unchanged')
check('ContractService::classContractId(id)' in toggle and 'UiFeedback::notify(' in toggle
      and 'Hợp đồng %2 có hiệu lực.' in toggle and 'Hợp đồng %2 đã hủy.' in toggle,
      'a non-modal success message shows the linked contract and its new status')
check('dashboardAllClasses' in method('createDashboardPage') and 'switchPage(4)' in method('createDashboardPage')
      and '"classWarning"' in details
      and all(old not in main + dialogs for old in ('reviewClasses', 'reviewClassList', 'showClassReview')),
      'the dashboard opens classes directly and the editor shows warnings inline')
check('countDuplicateAssignments(' not in main and '!brokenReferences && !invalidClasses' in main
      and 'ledger.ensureClassContracts(error)' in main,
      'startup protects against damaged records while allowing earlier assignments to resume')
check('openForClass(' in actions and
      'service_.forClass(classId)' in contract and 'focusContract(record->id)' in contract
      and 'ledger.ensureClassContracts(error)' in main and 'createContract' not in contract,
      'class rows open their own contract and startup fills missing contracts')
check('FileManager::lockedClasses()' in contract
      and 'lockedClasses_.contains(classLabel)' in body(contract, 'ContractPage::renderTables')
      and 'Lịch học trước khi khóa' in body(contract, 'ContractPage::contractHtml'),
      'locked classes remain identifiable on the contract list, detail view and PDF')
contract_rows = body(contract, 'ContractPage::rowActions')
check('Q_OBJECT' in contract_header and 'void classLockRequested(QString classId)' in contract_header
      and 'profileLockButton(group, locked, "toggleContractLock"' in contract_rows
      and 'classId = value(record.referenceId)' in contract_rows
      and 'locked = lockedClasses_.contains(classId)' in contract_rows
      and '" hợp đồng " + value(record.id) + " và lớp " + classId' in contract_rows
      and 'emit classLockRequested(classId)' in contract_rows
      and 'connect(contractPage, &ContractPage::classLockRequested' in main
      and 'toggleClassLock(classId.toStdString())' in main,
      'the contract lock follows the linked class state and uses the same one-click action')
check('contractNotes' in contract and 'paymentPreset' in contract
      and 'service_.update(' in contract and 'service_.addPayment(' in contract
      and all(action in contract_rows for action in ('contractView', 'contractEdit', 'contractPay', 'contractPdf'))
      and all(token not in contract for token in ('contractCancel', 'service_.cancel(', 'service_.create(', 'service_.remove(')),
      'contracts support viewing, editing, payment and PDF export while cancellation follows the class')
contract_edit = body(contract, 'ContractPage::editContract')
check('ContractService::classServiceFee(record.hourlyRate)' in body(contract, 'classFeeText')
      and 'display("Phí dịch vụ cố định", classFeeText(record))' in contract_edit
      and 'if (legacyFee) record.commission =' in contract_edit
      and 'row("Phí cố định", classFeeText(record))' in body(contract, 'ContractPage::contractHtml')
      and 'Chưa đặt phí' not in contract,
      'class fees are displayed consistently and only individual agreements allow fee edits')
check('hasZeroFee && paymentFilter_->count() == zeroFeeIndex' in contract
      and 'c.commission == 0 ? zeroFeeIndex' in contract
      and 'record.active && paid < record.commission' in contract_rows,
      'a separate filter is available for zero fees and they disable collection')
contract_details = body(contract, 'ContractPage::viewDetails')
void_payment = body(contract, 'ContractPage::voidPayment')
check('void ledgerChanged();' in contract_header
      and '&ContractPage::ledgerChanged, this, &MainWindow::refreshStatisticsMetrics' in main
      and all(0 <= section.find('QDialog::Accepted') < section.find('emit ledgerChanged();')
              for section in (body(contract, 'ContractPage::editContract'),
                              body(contract, 'ContractPage::recordPayment'), contract_details)),
      'accepted contract edits, payments and receipt cancellations update statistics immediately')
check('const ContractRecord record = *current;' in contract_details
      and 'saveContractPdf(&dialog, value(record.id), html)' in contract_details
      and 'service_.totalPaid(record.id) > 0' in contract_details
      and '"voidPayment"' in contract_details and 'voidPayment(record,' in contract_details
      and 'renderTables(' in contract_details
      and 'payment.contractId != record.id || payment.isVoided()' in void_payment
      and '!reason->text().trimmed().isEmpty()' in void_payment and 'service_.voidPayment(' in void_payment
      and all(field in body(contract, 'ContractPage::contractHtml')
              for field in ('payment.isVoided()', 'payment.voidedDate', 'payment.voidReason')),
      'receipt cancellation requires a reason, excludes voided receipts and preserves their history')

check('reactivateClassContract' not in contract and 'canceledWithClass' not in contract
      and 'có hiệu lực trở lại khi mở khóa lớp' in body(contract, 'ContractPage::contractHtml')
      and 'còn phải thu khi mở khóa lớp' in void_payment
      and 'validityBadge(c.active)' in body(contract, 'ContractPage::renderTables'),
      'all class contracts follow their class in details, PDF, status and receipt cancellation')
check('setMaxLength(18)' not in contract and '[0-9]{1,18}' in contract
      and 'classGrade(*lesson)' in body(contract, 'ContractPage::contractHtml')
      and 'classSubjects(*lesson)' in body(contract, 'ContractPage::contractHtml'),
      'amount inputs preserve invalid pasted digits and the PDF shows separate grade and subjects')
check('QEvent::Wheel' in app and 'qobject_cast<QComboBox*>' in app
      and 'qobject_cast<QAbstractSpinBox*>' in app and 'event->ignore()' in app,
      'scrolling across controls cannot change a date, time or combo value')
check(main.index('FileManager::loadClasses()') < main.index('FileManager::protectLoadedFiles()')
      < main.index('ledger.ensureClassContracts('),
      'a desktop session verifies its data before the first automatic save')

for control in ('createSearchPanel', 'statusTabs', 'styleTable', 'fitColumns', 'pager'):
    check(f'{control}(' in management and f'{control}(' in main and f'{control}(' in contract,
          f'{control} shared by management and contract pages')
check('UiFeedback::notify' in main and 'UiFeedback::notify' in contract and
      'setContractInputError' in contract,
      'nonmodal feedback and contract inline validation connected')
check('Qt::ElideRight' in management and 'resizeColumnsToContents()' in management,
      'tables size columns to content and elide long values')
ui_sources = '\n'.join(p.read_text(encoding='utf-8') for p in UI.iterdir() if p.suffix in {'.h', '.cpp'})
check('QEvent::ToolTip' in app and 'app.installEventFilter(' in app and
      not any(token in ui_sources for token in ('setToolTip(', 'QToolTip::showText(', 'Qt::ToolTipRole')),
      'hover tooltips are disabled across the application')
check('adminToday' in main and 'refreshDate()' in main and
      not any(token in ui_sources for token in ('dailySchedule', 'showDailySchedule', 'Lịch theo ngày')),
      'workspace header keeps the date without the daily schedule action')
default_no = re.compile(r'QMessageBox::Yes\s*\|\s*QMessageBox::No,\s*QMessageBox::No\)')
legacy = body(dialogs, 'MainWindow::showLegacyRecords')
has_legacy = body(dialogs, 'MainWindow::hasLegacyRecords')
check(default_no.search(legacy) and 'confirm.setDefaultButton(QMessageBox::No)' in void_payment
      and 'confirm.button(QMessageBox::No)->setText("Giữ phiếu")' in void_payment,
      'receipt cancellation and legacy recovery default to No')
check(all(f'next{role}Id(' in method(f'onAdd{role}') for role in ('Student', 'Tutor')),
      'profile IDs are allocated by the service')
check(all(token not in ui_sources for token in ('showTrash', 'Thùng rác', 'trashCategory'))
      and '&MainWindow::showLegacyRecords' in method('createSidebar')
      and all('legacyRecordsButton->setVisible(hasLegacyRecords())' in section
              for section in (method('createSidebar'), legacy))
      and all(token in has_legacy for token in ('deletedStudents()', 'deletedTutors()', 'contract.type != "CLASS"'))
      and 'ClassRow' not in legacy and 'contract.type == "CLASS"' in legacy
      and all(action in legacy for action in ('service.restoreStudent(', 'service.restoreTutor(',
              'ledger.restore(', 'legacySearch', 'legacyCategory', 'refreshAll();')),
      'legacy recovery is conditional and only restores old profiles and independent contracts')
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
icons.update(re.findall(r'panel\([^\n,]+,\s*"([\w-]+)"', profile_details))
for fn in (main, dialogs, contract, management, profile, profile_details, schedule, stats):
    icons.update(re.findall(r'setLucide\(\w+,\s*"([\w-]+)"', fn))
    icons.update(re.findall(r':/lucide/([\w-]+)\.png', fn))
for name in sorted(icons):
    check(name + '.png' in assets, f'icon available: {name}')
cmake = (ROOT / 'CMakeLists.txt').read_text(encoding='utf-8')
check(all(f'src/ui/{name}.cpp' in cmake for name in ('MainWindow', 'ManagementUi', 'ContractPage')),
      'Qt desktop target includes shared management controls')
print('RESULT | All static acceptance checks passed. QT EXECUTION NOT TESTED.')
