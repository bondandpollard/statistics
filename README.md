# statistics repository

## Purpose

A C++ application to calculate statistics for sets of numeric data entered by the user or loaded from a CSV file. The application calculates the mean and sample standard deviation and supports data exchange with the [Oracle APPSDEMO statistics application](https://github.com/bondandpollard/oracle-appsdemo).

## Description of functions

### Enter Data (option 1)

Enter a project description, followed by the labels and numeric values for 1 to 30 observations.

### Display Data (option 2)

Display the project description and the observations currently held in memory.

### SAVE Data (option 3)

Save the original observations to a raw-data CSV file. This file can be loaded back into the C++ application or imported into Oracle. It contains the project description and observations, not the calculated statistics.

### Load Data (option 4)

Load a raw-data CSV file into the application. Existing data is replaced only when the complete file has been successfully validated. A raw-data CSV filename can also be supplied on the command line:

```bash
./stats stats-testoracle.csv
```

### Calculate Statistics (option 5)

Display the count, arithmetic mean and sample standard deviation of the observations. The application displays a message if no data is available. For a single observation the mean is calculated, but the sample standard deviation is undefined.

### Print Results (option 6)

Write a human-readable text report containing the project description, observations, count, mean and sample standard deviation. Use a `.txt` filename. This is a report for viewing or printing, not a raw-data CSV file and not an input to either statistics application.

## Data interchange with Oracle APPSDEMO

### Raw-data CSV file format (input and output)

The common interface between the two applications is a CSV file containing the original numeric observations. The file has a header record followed by one or more data records:

```text
PROJECT,<project description>
<data item label>,<numeric value>
```

Example:

```csv
PROJECT,PL/SQL Exam Results
Fred,90
Jim,93
Ann,97
Ian,98
Steve F,100
Bruce Scott,99
Tiger,95
Mary,91
Connor McD,100
Seyi,96
Harsh,98
Peter,89
Doris,85
Winston,92
Charlie,91
Morse,90
```

For reliable interchange:

- Use exactly one `PROJECT` header followed by at least one observation. Oracle can import multiple projects from a file, but the C++ application supports one project per file.
- Use two comma-separated fields per record. Supply a project description and a label for each observation. Do not start observation labels with `PROJECT` (case-insensitive), which is reserved for project headers.
- Use finite numbers with a decimal point and no thousands separators. Negative and fractional values are supported. Use matching numeric settings in Oracle when importing.
- Use simple text descriptions and labels without commas, quotation marks or embedded line breaks, and avoid significant leading or trailing whitespace. The C++ application supports quoted fields and escaped quotation marks in its own files, but Oracle's raw-data exporter does not escape all text fields. Embedded line breaks are not supported by C++.
- Observe Oracle's applicable field length and numeric range/precision limits. C++ uses `double`, whereas Oracle uses `NUMBER`. C++ writes sufficient significant digits to preserve a `double` when reloaded; values such as `1.1` may consequently appear as `1.1000000000000001`. Arbitrary Oracle decimal values cannot necessarily be exchanged without rounding.

### Oracle to C++

1. Use `EXPORT.PROJECT_STATS_DATA` in APPSDEMO to export the original observations for a project. The returned filename has the form `stats_data_<ProjectID>_YYYYMMDD_HH24MISS.csv` in `DATA_HOME/data_out`.
2. Load that file using C++ option 4 (Load Data), or supply its filename on the command line.
3. Use option 5 (Calculate Statistics) to calculate the mean and sample standard deviation.

### C++ to Oracle

1. Enter or load observations into the C++ application.
2. Use option 3 (SAVE Data) to create a raw-data `.csv` file.
3. Copy the file to the Oracle application's `DATA_HOME/received` directory, using a new filename for the import.
4. Run `APP_HOME/com/import_stats.bat` in the configured APPSDEMO environment. The import creates a new project, calculates statistics and generates the statistics report CSV.

## Raw data versus reports

The data interchange format and the report formats serve different purposes. A `.csv` extension alone does not mean that a file can be imported.

| File type | Created by | Intended use | Raw-data import? |
| --- | --- | --- | --- |
| Raw-data CSV (e.g. `stats-testoracle.csv`) | C++ SAVE Data (option 3) | Original labelled observations; exchange between C++ and Oracle | Yes |
| Raw-data CSV (`stats_data_<ProjectID>_YYYYMMDD_HH24MISS.csv`) | Oracle `EXPORT.PROJECT_STATS_DATA` | Original labelled observations; exchange between Oracle and C++ | Yes |
| Statistics report CSV (`stats_<ProjectID>_YYYYMMDD_HH24MISS.csv`) | Oracle `EXPORT.PROJECT_STATS` | Project information, frequency table and calculated statistics for Excel | No |
| Statistics report CSV (`stats_<name>_YYYYMMDD_HH24MISS.csv`) | Oracle `EXPORT.STATS_EXPORT` | Frequency table and calculated statistics for Excel | No |
| Text report (e.g. `stats-testoracle-print.txt`) | C++ Print Results (option 6) | Human-readable data and calculated statistics for viewing or printing | No |

The Oracle statistics report CSV contains several sections with different record layouts. It is intended for opening in Excel, not for importing observations into either application. The C++ Print Results output is a formatted text report, not a CSV report, regardless of the filename supplied.

## Integration acceptance test

On 29 November 2026, raw data was exported from Oracle, loaded into C++, saved as a new raw-data CSV and imported back into Oracle. The bidirectional exchange was successful. The following project was also used to compare the calculated results in the C++ text report and Oracle statistics CSV (project 108):

```csv
PROJECT,Test Import to Oracle
First,1.1000000000000001
Second,2.0009999999999999
Third,3
Fourth,4.9900000000000002
```

| Statistic | C++ printed report | Oracle statistics CSV |
| --- | ---: | ---: |
| Count | 4 | 4 |
| Mean | 2.77275 | 2.7727500000 |
| Sample standard deviation | 1.66948 | 1.6694840271 |

The results agree to the precision displayed by C++. The printed report uses the default stream precision (six significant digits); this is separate from the higher precision used by SAVE Data. The raw-data file, not either report, should be used for further data exchange.
